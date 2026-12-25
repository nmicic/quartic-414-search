#!/usr/bin/env python3
"""Single-writer, resumable signed k=3/5 searches. One t interval per receipt."""
import argparse
from contextlib import ExitStack
import csv
import fcntl
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import subprocess
import time

from reference import holder_limit, verify


def require(ok, message):
    if not ok:
        raise ValueError(message)


def encode(obj):
    return json.dumps(obj,sort_keys=True,separators=(",",":")).encode()


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def save(path, data):
    tmp = path.with_suffix(path.suffix+".part")
    with tmp.open("wb") as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    tmp.replace(path)
    fd = os.open(path.parent,os.O_RDONLY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def rows(text, spec):
    lo, hi, first, last = spec
    result = []
    for fields in csv.reader(text.splitlines()):
        row = tuple(map(int,fields))
        a,b,c,d,e = row
        t,_ = verify(*row)
        require(lo<=e<=hi and first<=t<=last and b<=c<=d, f"misplaced hit {row}")
        result.append(row)
    require(len(set(result))==len(result), "duplicate hit")
    return result


def validate(raw, spec, plan_id):
    obj = json.loads(raw)
    r = obj["result"]
    require(obj["digest"]==sha256(encode(r)).hexdigest(), "corrupt receipt")
    require(r["plan"]==plan_id and r["spec"]==spec, "wrong cell or plan")
    m = re.fullmatch(r"k35 pairs=(\d+) progressions=(\d+) candidates=(\d+) "
                     r"survivors=(\d+) count=(\d+)", r["summary"])
    require(m, "bad worker summary")
    pairs, progressions, candidates, survivors, count = map(int,m.groups())
    found = rows(r["csv"],spec)
    require(count==len(found) and count<=survivors<=candidates and
            progressions<=candidates and (pairs or not progressions),
            "inconsistent worker counts")
    return found


def serve_cell(proc, spec):
    """A reply is complete only after the worker echoes the exact request."""
    request = " ".join(map(str,spec)).encode("ascii")
    proc.stdin.write(request+b"\n")
    proc.stdin.flush()
    lines = []
    for line in proc.stdout:
        require(line.endswith(b"\n"), "truncated worker reply")
        if line.startswith(b"done "):
            prefix = b"done "+request+b" "
            require(line.startswith(prefix), "wrong worker interval")
            return subprocess.CompletedProcess(spec,0,b"".join(lines),line[len(prefix):])
        lines.append(line)
    raise RuntimeError(f"worker stopped before completing {spec}")


def execute(binary, dest, lo, hi, chunk, audit=False, seconds=None,
            persistent=False, baseline=None):
    require(1<=lo<=hi and chunk>=1, "bad bounds")
    binary = binary.resolve(strict=True)
    end = holder_limit(hi)
    require(end>0, "upper endpoint too small")
    plan = dict(version=1, executable=digest(binary), lo=lo, hi=hi, tmax=end, chunk=chunk)
    if baseline:
        previous = json.loads((baseline/"plan.json").read_bytes())
        require(dict(previous,executable=plan["executable"])==plan,"baseline grid mismatch")
        baseline_id = sha256(encode(previous)).hexdigest()
    plan_id = sha256(encode(plan)).hexdigest()
    if not audit:
        dest.mkdir(parents=True,exist_ok=True)
    with (dest/".lock").open("rb" if audit else "ab") as lock, ExitStack() as stack:
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        meta = dest/"plan.json"
        if not audit and not meta.exists():
            require(all(p.name in (".lock","plan.json.part") for p in dest.iterdir()),
                    "unrecognized output directory")
            save(meta,encode(plan))
        require(meta.read_bytes()==encode(plan), "settings or executable changed")
        print("plan",plan_id,plan,flush=True)
        wall = time.monotonic()
        result = []
        proc = None
        for start in range(1,end+1,chunk):
            spec = [lo,hi,start,min(end,start+chunk-1)]
            path = dest/f"t{start:09d}.json"
            if not path.exists():
                require(not audit,f"missing {path}")
                before = time.monotonic()
                left = None if seconds is None else seconds-(before-wall)
                if left is not None and left<=0:
                    return 124
                if proc is None:
                    require(digest(binary)==plan["executable"], "executable changed")
                try:
                    if persistent and seconds is None:
                        if proc is None:
                            proc = stack.enter_context(subprocess.Popen(
                                [binary,"--serve"],stdin=subprocess.PIPE,stdout=subprocess.PIPE,
                                pass_fds=(lock.fileno(),)))
                        p = serve_cell(proc,spec)
                    else:
                        p = subprocess.run([binary,*map(str,spec)],capture_output=True,
                                           pass_fds=(lock.fileno(),),timeout=left)
                except subprocess.TimeoutExpired:
                    print("budget expired; resume at",spec,flush=True)
                    return 124
                elapsed = time.monotonic()-before
                summary = p.stderr.decode("ascii").strip()
                require(p.returncode==0, f"worker failed {spec}: {p.returncode} {summary}")
                r = dict(plan=plan_id,spec=spec,csv=p.stdout.decode("ascii"),
                         summary=summary,wall=elapsed)
                raw = encode(dict(result=r,digest=sha256(encode(r)).hexdigest()))
                found = validate(raw,spec,plan_id)
                if proc is None:
                    require(digest(binary)==plan["executable"], "executable changed")
                save(path,raw)
                print("saved",*spec,"hits",len(found),"seconds",round(elapsed,3),summary,flush=True)
            raw = path.read_bytes()
            result.extend(validate(raw,spec,plan_id))
            if baseline and (baseline/path.name).exists():
                other = (baseline/path.name).read_bytes()
                validate(other,spec,baseline_id)
                a,b = (json.loads(v)["result"] for v in (raw,other))
                require((a["summary"],a["csv"])==(b["summary"],b["csv"]),
                        f"baseline mismatch {spec}")
        if proc is not None:
            proc.stdin.close()
            require(proc.stdout.read()==b"" and proc.wait()==0, "worker shutdown failed")
            require(digest(binary)==plan["executable"], "executable changed")
        require(len(result)==len(set(result)), "overlap in merge")
        data = ("a,b,c,d,e\n"+"".join(",".join(map(str,row))+"\n"
                for row in sorted(result,key=lambda r:(r[-1],*r[:-1])))).encode()
        out = dest/"solutions.csv"
        if audit or out.exists():
            require(out.read_bytes()==data, "wrong merged file")
        else:
            save(out,data)
        print("complete",lo,hi,len(result),sha256(data).hexdigest(),flush=True)
        return 0


if __name__=="__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("binary",type=Path)
    p.add_argument("dest",type=Path)
    p.add_argument("lo",type=int)
    p.add_argument("hi",type=int)
    p.add_argument("--chunk",type=int,default=2000)
    p.add_argument("--audit",action="store_true")
    p.add_argument("--persistent",action="store_true",help="use the CUDA --serve protocol")
    p.add_argument("--seconds",type=int,help="wall limit per invocation, not part of the plan")
    raise SystemExit(execute(**vars(p.parse_args())))
