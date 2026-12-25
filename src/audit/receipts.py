#!/usr/bin/env python3
"""Reconcile completed GPU campaigns with the published catalog and scaled counts."""
import argparse
from bisect import bisect_right
from collections import Counter
import csv
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from src.common.catalog import ROOT, published, sha
from src.common.worker import encode, require, validate


def expected(rows, lo, hi, bands, chunk):
    """Predict each scaled copy from its primitive tuple, before reading any cells."""
    limit = (hi**4 - 1) // 10_000 + 1
    edges = [limit*i*i // (bands*bands) for i in range(bands + 1)]
    counts = Counter()
    for e, *roots in rows:
        if 3*e > hi:
            break
        # If three roots are divisible by 10 the largest plays the role of 5s.
        x, y = sorted(r//10 for r in roots if r % 10 == 0)[:2]
        t = x**4 + y**4
        for scale in range(max(3, (lo+e-1)//e), hi//e + 1):
            if scale % 2 == 0 or scale % 5 == 0:
                continue
            i = bisect_right(edges, t*scale**4) - 1
            require(0 <= i < bands, "scaled pair out of range")
            start = lo + ((scale*e-lo)//chunk)*chunk
            counts[i, start] += 1
    return counts


def audit(folder, reference, rows, out):
    plan = json.loads((folder / "plan.json").read_bytes())
    template = json.loads((ROOT / "data" / reference).read_bytes())
    require(plan == dict(template, binary=plan["binary"]), f"unexpected plan: {folder}")
    plan_id = sha(encode(plan))
    lo, chunk = plan["lo"], plan["chunk"]
    for hi, bands in plan["stages"]:
        stage = folder / f"{lo}-{hi}"
        counts = expected(rows, lo, hi, bands, chunk)
        found = []
        probes = cells = scaled = 0
        for i in range(bands):
            for start in range(lo, hi+1, chunk):
                path = stage / f"band-{i}" / f"{start}.json"
                cell = (hi, bands, i, start, min(start+chunk-1, hi))
                doc = json.loads(path.read_bytes())
                row = doc["result"]
                require(doc["sha256"] == sha(encode(row)) and row["plan"] == plan_id, path)
                header = row["header"]
                require(header["backend"] == "cuda" and
                        tuple(int(header[k]) for k in ("emax", "bands", "index")) == cell[:3], path)
                found.extend(validate(cell, row))
                seen = int(row["stats"]["scaled"])
                require(seen == counts[i, start], f"scaled count mismatch: {path}")
                cells += 1
                probes += int(row["stats"]["probes"])
                scaled += seen
        require(sorted(found) == [r for r in rows if lo <= r[0] <= hi], stage)
        out.writerow([lo, hi, bands, cells, probes, len(found), scaled])
        lo = hi + 1


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("replay", type=Path)
    parser.add_argument("extension", type=Path)
    args = parser.parse_args()
    rows = published()
    out = csv.writer(sys.stdout, lineterminator="\n")
    out.writerow(["first_e", "last_e", "bands", "cells", "probes", "primitive", "scaled"])
    audit(args.replay, "plan-10m.json", rows, out)
    audit(args.extension, "plan-20m.json", rows, out)
