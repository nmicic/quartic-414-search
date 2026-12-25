#!/usr/bin/env python3
"""Verify the frozen 20M catalog and its record-height application offline."""
import argparse
from collections import Counter
from pathlib import Path

from src.common.catalog import HEADER, parse, sha
from p0088 import check

ROOT = Path(__file__).resolve().parent
LIMIT = 20_000_000


def catalog(compare=None):
    for line in (ROOT / "SHA256SUMS").read_text().splitlines():
        expected, name = line.split()
        if sha((ROOT / name).read_bytes()) != expected:
            raise ValueError(f"SHA-256 mismatch: {name}")
    raw = (ROOT / "data/primitive-20m.csv").read_bytes()
    rows = parse(raw, 1, LIMIT)
    counts = Counter(e for e, *_ in rows)
    if Counter(counts.values()) != {1: 90822, 2: 599, 3: 2}:
        raise ValueError("unexpected multiplicities")
    if compare:
        # A combined CSV has exactly one header, regardless of stage count.
        lines = raw.splitlines(keepends=True)[1:]
        start = 0
        for lo in range(1, LIMIT, 2_000_000):
            hi = lo + 1_999_999
            stop = start
            while stop < len(rows) and rows[stop][0] <= hi:
                stop += 1
            plan = compare[0 if hi <= LIMIT // 2 else 1]
            path = plan / f"{lo}-{hi}" / "solutions.csv"
            if path.read_bytes() != HEADER.encode() + b"".join(lines[start:stop]):
                raise ValueError(f"stage differs: {path}")
            start = stop
        print("All ten stage files match the catalog.")
    print(f"Catalog: {len(rows):,} primitive solutions at {len(counts):,} distinct targets.")
    return counts.keys()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compare", type=Path, nargs=2, metavar=("REPLAY", "EXTENSION"),
                        help="compare two completed GPU campaigns with the published CSV")
    parser.add_argument("--catalog-only", action="store_true")
    parser.add_argument("--replay", metavar="HEIGHT|all",
                        help="run both strict-cap solvers for one fully blocked height or all")
    parser.add_argument("--delays", action="store_true", help="repeat the 500k first-offset searches")
    parser.add_argument("--jobs", type=int, default=1, help="parallel strict-cap tests")
    args = parser.parse_args()
    if args.jobs < 1 or (args.catalog_only and (args.replay or args.delays)):
        parser.error("check --jobs and remove --catalog-only for replay")
    tops = catalog(args.compare)
    if not args.catalog_only:
        check.verify(tops, LIMIT, args)
        if not (args.replay or args.delays):
            print("Arithmetic only. Use --replay or --delays for negative searches.")
