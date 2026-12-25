#!/usr/bin/env python3
"""Rebuild the three target lists and check the reported positive rows offline."""
import argparse
from collections import Counter
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from src.common.catalog import eligible, parse, published, sha

LIMIT = 20_000_000
BOUND = 37_368_261
CONTROLS = {5640243, 12059817, 18590607, BOUND}
# S >= 4, S = 3 and S = 2. Hashes include four extra controls per run.
SCREENS = {
    4: ("ce49602a493f264750518282dd815f18c722c6ff8696f1df9535e2cc5134fc46", {4: 153, 5: 20, 6: 2}),
    3: ("32e9e91905cf7997d91d08c4bce0d50e552c91dce8d43875fa1431a8e4ddf54d", {3: 1419, 4: 48}),
    2: ("6c0cedbbdf70825e961e6e106d9b08025ca3498d12274aadd4f35d7b8bb4dbee", {2: 15821, 3: 287, 4: 6}),
}


def check(level):
    primitive = Counter(e for e, *_ in published())
    scaled = Counter()
    for d, count in primitive.items():
        # A proper scale at an eligible top is odd, at least 3 and prime to 5.
        for k in range(3, BOUND // d + 1, 2):
            if k % 5:
                scaled[k*d] += count
    if scaled[BOUND] != 8:
        raise ValueError("eight scaled witnesses not recovered")

    raw = Path(__file__).with_name("sparse-rows.csv").read_bytes()
    hits = Counter(e for e, *_ in parse(raw, LIMIT + 1, BOUND - 1))
    if any(scaled[e] < 2 for e in hits):
        raise ValueError("primitive row outside the three screens")
    groups = {}
    for key, (digest, expected) in SCREENS.items():
        targets = {e for e, n in scaled.items() if LIMIT < e < BOUND and min(n, 4) == key}
        data = "".join(f"{e}\n" for e in sorted(targets | CONTROLS)).encode("ascii")
        if sha(data) != digest:
            raise ValueError(f"target list mismatch for screen {key}")
        counts = Counter(scaled[e] + hits[e] for e in targets)
        if counts != expected:
            raise ValueError(f"multiplicity mismatch for screen {key}: {counts}")
        groups[key] = data
    remaining = eligible(BOUND - 1) - eligible(LIMIT)
    one = sum(n == 1 for e, n in scaled.items() if LIMIT < e < BOUND)
    zero = remaining - sum(LIMIT < e < BOUND for e in scaled)
    if (one, zero) != (257350, 6672198):
        raise ValueError("unexpected number of unscreened targets")
    if level:
        sys.stdout.buffer.write(groups[level])
    else:
        print(f"Checked {sum(hits.values())} primitive rows at {len(hits)} tops "
              f"and {remaining - one - zero} selected targets. Not a search replay.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tops", type=int, choices=SCREENS, help="emit one target list including controls")
    check(parser.parse_args().tops)
