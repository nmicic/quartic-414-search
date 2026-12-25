"""Small deterministic comparisons. Run with the production or test builds."""
import argparse
from pathlib import Path
import subprocess

from jobs import require
from reference import MR_SEED


def run(binary, args):
    p = subprocess.run([binary,*map(str,args)],capture_output=True,check=True)
    return p.stdout,p.stderr


def check(fast,wide,extra):
    for spec in [
        (1,100000,1,1800),
        (99990001,100000000,1251,1874),
        (99999990,100000040,1,1000),
        (124999001,125000000,1,750),
        (799999001,800000000,1,1000),
        (799999001,800000000,10777200,10779000),
        (799999001,800000000,14316000,14321760),
        (799999001,800000000,19199990,19200000),
        (799999991,800000000,390625,390625),
    ]:
        results = [run(binary,spec) for binary in [fast,wide,*extra]]
        require(len(set(results))==1, f"{spec}: {results}")
        print(spec,results[0][1].decode().strip())

    # Also exercise e, first and step values above the fast bound.
    for spec in [(800000001,800000200,1,1250),(9999999001,10000000000,179020001,179021000)]:
        out,summary = run(wide,spec)
        require(not out and b"candidates=0 " not in summary, f"{spec}: {out} {summary}")
        print(spec,summary.decode().strip())

    a,b,c,d,e = MR_SEED
    expected = (",".join(map(str,(a,*sorted((b,c,d)),e)))+"\n").encode()
    for x in (b,c,d):
        out,summary = run(wide,["--probe",e,(e-a)//27,x])
        require(out==expected and summary.endswith(b" count=1\n"), "seed probe failed")
    print("known seed recovered in three placements")


if __name__=="__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("fast","wide"):
        p.add_argument(name,type=Path)
    p.add_argument("extra",type=Path,nargs="*")
    args = p.parse_args()
    check(args.fast.resolve(),args.wide.resolve(),[b.resolve() for b in args.extra])
