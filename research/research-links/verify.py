"""Exact checks for the two fixed ratios; --catalog also scans the published 20M CSV."""

import argparse
import sys
from itertools import combinations, product
from math import gcd
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from src.common.catalog import published

HALF = 10_000_000

# (X,Y,Z,t) as in https://math.stackexchange.com/a/5146852
POINTS = {
    (16, 1037): [(3918, 4821, 15084, 73), (1205302, 1303457, 1428724, 8389)],
    (12314, 57939): [(1286, 1974, 11579, 1), (26502, 684083, 1738538, 151)],
}


def check(condition, detail):
    if not condition:
        raise ValueError(detail)


def check_proof():
    # Degree <= 4 in each variable, so five values per variable suffice.
    for b, c in product(range(5), repeat=2):
        check((b + c) ** 4 + b**4 + c**4 == 2 * (b * b + b * c + c * c) ** 2, (b, c))
    for a, d, m in product(range(5), repeat=3):
        lhs = (a + m * d) ** 4 - (1 + m) * a**4 + m * (a - d) ** 4
        bracket = 6 * a * a + 4 * (m - 1) * a * d + (m * m - m + 1) * d * d
        check(lhs == m * (1 + m) * d * d * bracket, (a, d, m))
    for a, d in product(range(13), repeat=2):
        if a or d:
            check((a**4 + d**4) % 13, (a, d))
            check(((d - 2 * a) ** 2 + 2 * a * a) % 13, (a, d))
    for (p, q), points in POINTS.items():
        n, rem = divmod(q**4 - p**4, 625)
        check(gcd(p, q) == 1 and gcd(p * q, 5) == 1 and not rem, (p, q))
        check(n % 13 == 0 and n % 169 != 0 and n % 16 == 1, n)
        for x, y, z, t in points:
            check(gcd(x, y, z, t) == 1 and x**4 + y**4 + z**4 == n * t**4, (x, y, z, t))
        cap = 2 * HALF // q
        next_t = cap + 1
        while gcd(next_t, 10) != 1:
            next_t += 1
        print(
            f"{p}/{q}: N={n}, N mod 169={n % 169}, t bounds {HALF // q} -> {cap}, "
            f"next t coprime to 10: {next_t}"
        )
    print("Polynomial, mod 13 and published point checks passed.")


def catalog():
    return [(a, b, c, d, e) for e, a, b, c, d in published()]


def scan(rows):
    repeated = [r for r in rows if len(set(r[:4])) < 4]
    check(repeated == [(110135, 244580, 244580, 249568, 325193)], repeated)
    for bound in (10**6, HALF, 2 * HALF):
        sample = [r for r in rows if r[-1] <= bound]
        strict = sum(len(set(r[:4])) == 4 for r in sample)
        print(
            f"e <= {bound}: {len(sample)} primitive rows, {strict} strictly increasing, "
            f"weighted {(len(sample) + strict) / 2}"
        )
    for (p, q), expected in POINTS.items():
        found = []
        for *roots, e in rows:
            t, rem = divmod(e, q)
            if rem or p * t not in roots:
                continue
            roots.remove(p * t)
            check(all(x % 5 == 0 for x in roots), roots)
            x, y, z = roots
            found.append((x // 5, y // 5, z // 5, t))
        found.sort(key=lambda point: point[-1])
        check(found == expected, (p, q, found))
        print(f"{p}/{q}: {found}")

    # Independent secondary check: proportional summands, not a ratio to e.
    hits = []
    for *roots, e in rows:
        for i, j in combinations(range(4), 2):
            if 4 * roots[i] == 3 * roots[j]:
                b, c = (x for k, x in enumerate(roots) if k not in (i, j))
                hits.append((roots[i] // 3, b, c, e))
    check(len(hits) == 1, hits)
    a, b, c, e = hits[0]
    check(gcd(a, b, c, e) == 1 and 337 * a**4 + b**4 + c**4 == e**4, hits)
    residual = min(
        abs(337 * a + p**3 * (s * b + u * c) - q**3 * v * e)
        for p, q in ((3, 4), (4, 3))
        for s, u, v in product((-1, 1), repeat=3)
    )
    check(residual > 0, hits)
    print(f"n=337: {hits[0]}, minimum absolute plane residual {residual}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--catalog", action="store_true", help="scan the 20M catalog")
    args = parser.parse_args()
    check_proof()
    if args.catalog:
        scan(catalog())
