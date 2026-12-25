"""Compare the deployed U32 device against direct GMP, including forced retries."""
import random
import subprocess
from pathlib import Path

from check_workers import run
from jobs import digest, require, serve_cell
from reference import holder_limit


def cases():
    rng = random.Random(41432)
    for hi in (1500000000,2147483647,2147483651,3000000000,4000000000,4294967295):
        yield (hi-1200,hi,1,1250)
        yield (hi-75,hi,390625,390625)
        last = holder_limit(hi)
        yield (hi-125000,hi,last-255,last+50)
        yield (hi-32767,hi,17179000,17181000)
        for _ in range(12):
            t = rng.randrange(1,last)
            yield (hi-rng.randrange(1000,50000),hi,t,t+99)
    # 9 has a particularly small CRT step. Exercise a long signed range.
    yield (4294966295,4294967295,9,9)
    for t in (32000000,45000000,65000000,75600000):
        yield (4294867295,4294967295,t,t+1000)


def main():
    checks = 0
    with subprocess.Popen(["./u32","--serve"],stdin=subprocess.PIPE,stdout=subprocess.PIPE) as proc:
        for i,spec in enumerate(cases()):
            expected = run("./gmp",spec)
            p = serve_cell(proc,spec)
            require((p.stdout,p.stderr)==expected,f"CUDA mismatch: {spec}")
            if i%16==0 or i>=96:
                require(run("./retry32",spec)==expected,f"retry mismatch: {spec}")
                checks += 1
            print(i,spec,expected[1].decode().strip(),flush=True)
        proc.stdin.close()
        require(proc.wait()==0,"bad worker exit")
    require(subprocess.run(["./u32","4294967295","4294967296","1","1"]).returncode==2,
            "accepted 33-bit e")
    print("verified",i+1,"cases",checks,"retry cases",digest(Path("u32")))


if __name__=="__main__":
    main()
