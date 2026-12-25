#!/usr/bin/env python3
"""Run or resume a single inclusive interval. Never merge different builds."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from src.common.catalog import HEADER, eligible, parse, sha

BINARY = ROOT / "build" / "search414"


def validate(data, entry, lo, hi, digest):
    if entry["binary_sha256"] != digest or entry["csv_sha256"] != sha(data):
        raise ValueError("binary or CSV hash mismatch")
    stats = entry["stats"]
    expected = dict(lo=lo, hi=hi, tested=eligible(hi)-eligible(lo-1), tuples=len(parse(data, lo, hi)))
    if any(int(stats[k]) != v for k, v in expected.items()):
        raise ValueError(f"incomplete chunk: {stats}")


def atomic(path, data):
    tmp = path.with_suffix(path.suffix + ".partial")
    tmp.write_bytes(data)
    tmp.replace(path)


def run(lo, hi, step, dest):
    if not (1 <= lo <= hi <= 20000000 and 1 <= step <= 1000000):
        raise ValueError("require 1 <= lo <= hi <= 20000000 and 1 <= chunk <= 1000000")
    digest = sha(BINARY.read_bytes())
    dest.mkdir(parents=True, exist_ok=True)
    spec = dict(lo=lo, hi=hi, chunk=step, binary_sha256=digest)
    plan = dest / "plan.json"
    if plan.exists():
        if json.loads(plan.read_bytes()) != spec:
            raise ValueError("use a new run directory for a different build or range")
    elif not any(dest.iterdir()):
        atomic(plan, json.dumps(spec, indent=2).encode())
    else:
        raise ValueError("run directory not empty and no plan found")

    merged = bytearray(HEADER.encode())
    for start in range(lo, hi+1, step):
        end = min(start+step-1, hi)
        result = dest / f"{start}-{end}.csv"
        manifest = result.with_suffix(".json")
        if manifest.exists():
            data = result.read_bytes()
            entry = json.loads(manifest.read_bytes())
            validate(data, entry, start, end, digest)
            print("verified", result, flush=True)
        else:
            print("searching", start, end, flush=True)
            t = time.monotonic()
            p = subprocess.run([BINARY, str(start), str(end)], capture_output=True)
            if p.returncode:
                raise RuntimeError(f"search failed ({p.returncode}): {p.stderr!r}")
            if sha(BINARY.read_bytes()) != digest:
                raise ValueError("binary changed during search")
            data = p.stdout
            stats = dict(x.split("=", 1) for x in p.stderr.decode().split())
            entry = dict(binary_sha256=digest, csv_sha256=sha(data),
                         wall=time.monotonic()-t, stats=stats)
            validate(data, entry, start, end, digest)
            atomic(result, data)
            atomic(manifest, json.dumps(entry, indent=2).encode())
            print(p.stderr.decode().strip(), flush=True)
        merged.extend(data.split(b"\n", 1)[1])
    output = dest / "solutions.csv"
    parse(merged, lo, hi)
    if output.exists() and output.read_bytes() != merged:
        raise ValueError("existing merged file disagrees")
    atomic(output, merged)
    print("complete", lo, hi, "sha256", sha(merged))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("lo", type=int)
    parser.add_argument("hi", type=int)
    parser.add_argument("dest", type=Path)
    parser.add_argument("--chunk", type=int, default=1000)
    args = parser.parse_args()
    run(args.lo, args.hi, args.chunk, args.dest)
