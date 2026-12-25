#!/usr/bin/env python3
"""Find positive rational cube parameters in canonical primitive quartic CSVs."""
import argparse
import csv
from itertools import product
from math import gcd
from pathlib import Path
import sys


def hits(row, cubes):
    *roots, e = row
    seen = set()
    for signs in product((-1, 1), repeat=4):
        signed = tuple(s*x for s, x in zip(signs, roots))
        total = sum(signed)
        for i, a in enumerate(signed):
            u, v = e-a, total-a
            if v <= 0:
                continue
            g = gcd(u, v)
            num, den = cubes.get(u//g), cubes.get(v//g)
            if num and den and (num, den) not in seen:
                seen.add((num, den))
                yield num, den, a, *signed[:i], *signed[i+1:], e


def scan(paths):
    out = csv.writer(sys.stdout, lineterminator="\n")
    out.writerow(("k_num", "k_den", "a_signed", "b_signed", "c_signed", "d_signed", "e"))
    seen = set()
    cubes = {}
    count = 0
    for path in paths:
        with path.open(newline="", encoding="utf-8-sig") as src:
            reader = csv.reader(src)
            if next(reader, None) != list("abcde"):
                raise ValueError(f"{path}: expected a,b,c,d,e")
            for line, fields in enumerate(reader, 2):
                row = tuple(map(int, fields))
                a, b, c, d, e = row
                if not (0 < a <= b <= c <= d < e and gcd(*row) == 1
                        and a**4+b**4+c**4+d**4 == e**4 and row not in seen):
                    raise ValueError(f"{path}:{line}: invalid or repeated tuple")
                seen.add(row)
                # The numerator is < 2e and the positive denominator < 3e.
                while (len(cubes)+1)**3 <= 3*e:
                    i = len(cubes)+1
                    cubes[i**3] = i
                for hit in hits(row, cubes):
                    out.writerow(hit)
                    count += 1
    print(f"{len(seen)} primitive rows, {count} (row, k) hits", file=sys.stderr)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("catalog", nargs="+", type=Path)
    scan(parser.parse_args().catalog)
