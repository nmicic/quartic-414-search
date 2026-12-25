#!/usr/bin/env python3
"""Recompute odd/even bands with native band414, or compare complete cells."""
import argparse
from decimal import Decimal
import fcntl
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from src.common.catalog import sha
from src.common.worker import atomic, encode, receipt, require, search


def load_plan(directory):
    plan = json.loads((directory/"plan.json").read_bytes())
    return plan, sha(encode(plan))


def cells(plan, parity):
    lo, chunk = plan["lo"], plan["chunk"]
    for hi,bands in plan["stages"]:
        for i in range(bands-1,-1,-1):
            if i%2==parity:
                folder = Path(f"{lo}-{hi}")/f"band-{i}"
                yield [((hi,bands,i,n,min(n+chunk-1,hi)),folder/f"{n}.json")
                       for n in range(lo,hi+1,chunk)]
        lo = hi+1


def read(path, cell, digest, backend):
    receipt(path,cell,digest)
    row = json.loads(path.read_bytes())["result"]
    h = row["header"]
    require(h["backend"]==backend and tuple(int(h[k]) for k in ("emax","bands","index"))==cell[:3],
            f"wrong header {path}")
    return row


def compare(cell, gpu, cpu):
    require(cpu["csv"]==gpu["csv"], f"CSV differs {cell}")
    require(cpu["header"]["pairs"]==gpu["header"]["pairs"], f"pair count differs {cell}")
    # Different filters deliberately have different false positives and sizes.
    for k in ("lo","hi","tested","tuples","scaled","probes","blocks","runs","hsum"):
        a,b = cpu["stats"][k],gpu["stats"][k]
        require(a==b,f"{cell} {k} differs: CPU {a}, GPU {b}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("gpu", type=Path, help="copy of GPU run (at least plan.json)")
    parser.add_argument("out", type=Path, help="separate CPU shard")
    parser.add_argument("parity", type=int, choices=[0,1])
    parser.add_argument("--run", type=Path, metavar="BINARY", help="otherwise compare only")
    parser.add_argument("--complete", action="store_true", help="fail if any receipt is absent")
    args = parser.parse_args()
    gpu,gid = load_plan(args.gpu)
    require(gpu["backend"]=="cuda" and gpu["version"]==1, "not a CUDA plan")
    dest = args.out
    lock = None
    if args.run:
        dest.mkdir(parents=True,exist_ok=True)
        lock = (dest/".lock").open("a")
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        binary = args.run.resolve(strict=True)
        plan = dict(gpu,backend="band414",options={},binary=sha(binary.read_bytes()),
                    gpu_plan=gid,parity=args.parity)
        manifest = dest/"plan.json"
        if not manifest.exists():
            require(all(p.name in (".lock","plan.json.partial") for p in dest.iterdir()),
                    "nonempty CPU directory without plan")
            atomic(manifest,encode(plan))
        require(load_plan(dest)[0]==plan, "settings or binary changed")
    cpu,cid = load_plan(dest)
    require(cpu["backend"]=="band414" and cpu["gpu_plan"]==gid and cpu["parity"]==args.parity,
            "wrong CPU shard or GPU plan")
    matched = active = probes = tuples = cpu_only = pending = 0
    cpu_seconds = gpu_seconds = Decimal(0)
    for band in cells(gpu,args.parity):
        if args.run:
            (dest/band[0][1].parent).mkdir(parents=True,exist_ok=True)
            work = []
            for cell,rel in band:
                path = dest/rel
                if path.exists():
                    receipt(path,cell,cid)
                else:
                    work.append((cell,path))
            if work:
                print("starting",band[0][0][:3],"remaining",len(work),flush=True)
                for j in range(0,len(work),512):
                    search(binary,cpu,cid,work[j:j+512],lock)
        for cell,rel in band:
            if not (dest/rel).exists():
                pending+=1
                continue
            row = read(dest/rel,cell,cid,"band414")
            if not (args.gpu/rel).exists():
                cpu_only+=1
                continue
            gpu_row = read(args.gpu/rel,cell,gid,"cuda")
            compare(cell,gpu_row,row)
            # Use only matching search intervals. Setup times repeat in every cell header.
            cpu_seconds += Decimal(row["stats"]["seconds"])
            gpu_seconds += Decimal(gpu_row["stats"]["seconds"])
            n = int(row["stats"]["probes"])
            matched+=1
            active+=int(n>0)
            probes+=n
            tuples+=int(row["stats"]["tuples"])
    print(f"parity={args.parity} matched={matched} with_probes={active} probes={probes} "
          f"tuples={tuples} cpu_only={cpu_only} cpu_pending={pending}")
    if matched and gpu_seconds > 0:
        print(f"Matched interval seconds: CPU={cpu_seconds:.3f} CUDA={gpu_seconds:.3f} "
              f"CPU/CUDA={cpu_seconds/gpu_seconds:.2f}x")
    require(not args.complete or not (cpu_only or pending), "incomplete comparison")


if __name__=="__main__":
    main()
