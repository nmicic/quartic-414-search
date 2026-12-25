"""Band worker protocol and durable receipts shared by CUDA and CPU audits."""
import json
import os
import subprocess

from .catalog import HEADER, eligible, parse, sha


def encode(obj):
    return json.dumps(obj, sort_keys=True, separators=(",", ":")).encode()


def atomic(path, data):
    tmp = path.with_suffix(path.suffix+".partial")
    with tmp.open("wb") as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    tmp.replace(path)
    fd = os.open(path.parent, os.O_RDONLY)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def require(ok, message):
    if not ok:
        raise ValueError(message)


def validate(cell, row):
    emax, bands, index, lo, hi = cell
    require(row["cell"] == list(cell), f"misplaced receipt {cell}")
    stats = row["stats"]
    data = row["csv"].encode("ascii")
    rows = parse(data, lo, hi)
    require([int(stats[k]) for k in ("lo","hi","tested","tuples")] ==
            [lo,hi,eligible(hi)-eligible(lo-1),len(rows)], f"bad interval counts {cell}")
    for k in ("runs","probes","hsum","blocks","scaled","exact","launches"):
        require(int(stats[k]) >= 0, f"invalid {k}")
    limit = (emax**4-1)//10000+1
    for _, *roots in rows:
        a,b = sorted(x//10 for x in roots if x%10==0)[:2]
        require(limit*index**2//bands**2 <= a**4+b**4 < limit*(index+1)**2//bands**2,
                f"tuple in wrong band {cell}")
    return rows


def receipt(path, cell, plan_id):
    envelope = json.loads(path.read_bytes())
    row = envelope["result"]
    require(envelope["sha256"] == sha(encode(row)) and row["plan"] == plan_id,
            f"receipt checksum or plan mismatch: {path}")
    return validate(cell, row)


def fields(line):
    return dict(word.split("=",1) for word in line.split())


def search(binary, plan, plan_id, work, lock):
    """Keep the table resident. Commit only after the backend's completion marker."""
    spec = work[0][0][:3]
    env = {k:v for k,v in os.environ.items() if not k.startswith("Q414_")}
    cmd = [binary, *map(str,spec)]
    for cell,_ in work:
        cmd.extend(map(str,cell[3:]))
    require(sha(binary.read_bytes())==plan["binary"], "executable changed")
    # Inherit the writer lock so a parent crash cannot start a second worker
    # while the old one is still finishing its current interval.
    with subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          env={**env, **plan["options"]}, pass_fds=(lock.fileno(),),
                          text=True, encoding="ascii") as p:
        try:
            first = p.stdout.readline()
            require(first.startswith("emax="), f"index setup failed: {first}")
            header = fields(first)
            require(header["backend"]==plan["backend"] and
                    tuple(int(header[k]) for k in ("emax","bands","index"))==spec,
                    f"wrong search backend or band: {header}")
            require(p.stdout.readline()==HEADER, "bad CSV header")
            lanes = None
            for cell,path in work:
                data = [HEADER]
                while True:
                    line = p.stdout.readline()
                    if line.startswith("lo="):
                        stats = fields(line)
                        break
                    if line.startswith("# tune_e="):
                        lanes = int(fields(line[2:])["lanes"])
                    elif line and line[0].isdigit():
                        data.append(line)
                    else:
                        raise RuntimeError(f"interrupted at {cell}: {line!r}")
                marker = p.stdout.readline()
                tag = "counted" if plan["backend"]=="band414" else "checked"
                require(marker==f"# {tag}={cell[-1]}\n", f"missing {tag} marker {cell}: {marker}")
                row = dict(cell=list(cell), plan=plan_id, stats=stats, header=header,
                           csv="".join(data), lanes=lanes)
                validate(cell,row)
                atomic(path,encode(dict(result=row,sha256=sha(encode(row)))))
                print("saved", *cell, "rows",stats["tuples"],"s",stats["seconds"],
                      "lanes",lanes,flush=True)
            extra = p.stdout.read()
            require(p.wait()==0 and not extra, f"worker failed: {extra}")
        except BaseException:
            if p.poll() is None:
                p.terminate()
            raise
