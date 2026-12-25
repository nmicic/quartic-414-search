#!/usr/bin/env python3
"""Single-card band search. Repeat the identical command to resume."""
import argparse
import fcntl
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from src.common.catalog import HEADER, parse, sha
from src.common.worker import atomic, encode, receipt, require, search


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--lo", type=int, default=10000001)
    parser.add_argument("--stage", nargs=2, type=int, action="append", metavar=("END","BANDS"))
    parser.add_argument("--chunk",type=int,default=25000)
    parser.add_argument("--cpu-test",action="store_true")
    args = parser.parse_args()
    stages = args.stage or [[12000000,160],[14000000,218],[16000000,285],
                            [18000000,360],[20000000,445]]
    lo = args.lo
    require(1<=args.chunk<=1000000, "bad chunk")
    for hi,bands in stages:
        require(1<=lo<=hi<=100000000 and 1<=bands<=100000, "bad stage")
        lo = hi+1
    binary = args.binary.resolve(strict=True)
    options = dict(Q414_CHECKPOINT="1")
    if not args.cpu_test:
        options.update(Q414_DEVICE_INDEX="1",Q414_LOAD="9",Q414_LANES="32",
                       Q414_BLOCKS_PER_SM="12",Q414_AUTOTUNE="1",Q414_L2="1")
    plan = dict(version=1, binary=sha(binary.read_bytes()), options=options,
                backend="cpu" if args.cpu_test else "cuda", lo=args.lo, stages=stages,
                chunk=args.chunk)
    dest = args.out
    dest.mkdir(parents=True,exist_ok=True)
    lock = (dest/".lock").open("a")
    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    manifest = dest/"plan.json"
    if manifest.exists():
        require(json.loads(manifest.read_bytes())==plan, "range, settings or binary changed")
    else:
        require(all(p.name in (".lock","plan.json.partial") for p in dest.iterdir()),
                "nonempty destination without plan")
        atomic(manifest,encode(plan))
    plan_id = sha(encode(plan))
    print("plan",plan_id,plan,flush=True)
    lo = args.lo
    for hi,bands in stages:
        stage = dest/f"{lo}-{hi}"
        stage.mkdir(exist_ok=True)
        result = []
        for i in range(bands-1,-1,-1):
            folder = stage/f"band-{i}"
            folder.mkdir(exist_ok=True)
            cells = [((hi,bands,i,start,min(start+args.chunk-1,hi)),folder/f"{start}.json")
                     for start in range(lo,hi+1,args.chunk)]
            missing = []
            for cell,path in cells:
                if path.exists():
                    receipt(path,cell,plan_id)
                else:
                    missing.append((cell,path))
            if missing:
                print("starting",hi,i,"remaining",len(missing),"of",len(cells),flush=True)
                for j in range(0,len(missing),512):
                    search(binary,plan,plan_id,missing[j:j+512],lock)
            for cell,path in cells:
                result.extend(receipt(path,cell,plan_id))
        data = (HEADER+"".join(f"{a},{b},{c},{d},{e}\n" for e,a,b,c,d in sorted(result))).encode()
        parse(data,lo,hi)
        output = stage/"solutions.csv"
        require(not output.exists() or output.read_bytes()==data, "merged CSV mismatch")
        atomic(output,data)
        print("complete",lo,hi,len(result),sha(data),flush=True)
        lo = hi+1


if __name__=="__main__":
    main()
