#!/usr/bin/env python3
"""Exact projections of the 20M positive primitive quartic catalog."""
from collections import Counter, defaultdict
from itertools import chain, combinations, groupby
from math import gcd, isqrt
from operator import itemgetter
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from src.common.catalog import published

HALF = 10_000_000
LIMIT = 2 * HALF


def check(condition, detail):
    if not condition:
        raise ValueError(detail)


def catalog():
    return [(a, b, c, d, e) for e, a, b, c, d in published()]


def half(e):
    return "L" if e <= HALF else "H"


def histogram(label, counts, lo, hi):
    cells = []
    for k in range(1, max(counts) + 1):
        n = counts.count(k, lo, hi + 1)
        first = counts.find(bytes([k]), lo, hi + 1) if n else "-"
        cells.append(f"{k}:{n}@{first}")
    print(label, *cells)


def tops(rows):
    prim = Counter(r[4] for r in rows)
    print(f"{len(rows)} primitive rows at {len(prim)} tops")
    print("Multiplicity: ways:tops@least_top (positive multiplicities only)")
    for name in ("L", "H"):
        counts = Counter(n for e, n in prim.items() if half(e) == name)
        first = {k: min(e for e, n in prim.items() if n == k and half(e) == name)
                 for k in counts}
        nrows = sum(k * n for k, n in counts.items())
        print(f"primitive {name} ({nrows} rows at {sum(counts.values())} tops)",
              *(f"{k}:{counts[k]}@{first[k]}" for k in sorted(counts)))

    # Proper divisors only: all are in range even at twice the input ceiling.
    counts = bytearray(2 * LIMIT + 1)
    for e, n in prim.items():
        for top in range(2 * e, len(counts), e):
            counts[top] += n
    histogram("nonprimitive 1..40M", counts, 1, 2 * LIMIT)
    del counts[LIMIT + 1:]
    for e, n in prim.items():
        counts[e] += n
    histogram("all L", counts, 1, HALF)
    histogram("all H", counts, HALF + 1, LIMIT)
    added = Counter((counts[e], n) for e, n in prim.items() if e > HALF)
    print("H tops using H rows (total ways,H ways):tops",
          *(f"({k},{n}):{m}" for (k, n), m in sorted(added.items())))
    for row in rows:
        if len(set(row)) < 5:
            print("repeated summand:", row)
            for top in range(row[4], LIMIT + 1, row[4]):
                counts[top] -= 1
    histogram("distinct summands 1..20M", counts, 1, LIMIT)

    print("\nDisjoint witnesses: primitive top * factor -> summands")
    examples = {5_971_231: 3, 12_086_361: 3, 12_059_817: 5, 18_590_607: 6, 37_368_261: 8}
    for top, ways in examples.items():
        print(f"top {top} fourth power {top**4}")
        used = set()
        for *roots, e in rows:
            if top % e == 0:
                k = top // e
                terms = tuple(x * k for x in roots)
                check(sum(x**4 for x in terms) == top**4 and gcd(*terms, top) == k, terms)
                check(len(set(terms)) == 4 and used.isdisjoint(terms), terms)
                used.update(terms)
                print(f"  {e} * {k} -> {terms}")
        check(len(used) == 4 * ways, top)


def shared(rows):
    print("\nUnscaled row pairs per common coordinate (S=summand, T=top)")
    uses = defaultdict(list)
    counts = Counter()
    for row in rows:
        h = half(row[4])
        for x in set(row):
            role = "T" if x == row[4] else "S"
            for old, other in uses[x]:
                counts[old + h, other + role] += 1
            uses[x].append((h, role))
    for band in ("LL", "LH", "HH"):
        print(band, *(f"{kind}:{counts[band, kind]}" for kind in ("SS", "TS", "TT")))
    peak = max(map(len, uses.values()))
    print(f"Coordinates in {peak} rows (maximum):",
          *sorted(x for x, hits in uses.items() if len(hits) == peak))


def ratio(x, y):
    d = gcd(x, y)
    return min(x, y) // d, max(x, y) // d


def identity(terms):
    """Signed roots encode signs of terms, not signs inside fourth powers."""
    d = gcd(*terms)
    a = tuple(sorted(x // d for x in terms if x > 0))
    b = tuple(sorted(-x // d for x in terms if x < 0))
    check(len(a) == len(b) and sum(x**4 for x in a) == sum(x**4 for x in b), terms)
    return tuple(sorted((a, b)))


def joins(rows):
    index = {}
    doubles = {}
    for row in rows:
        for x, y in sorted(set(combinations(row, 2))):
            key = ratio(x, y)
            if key in index:
                check(key not in doubles, ("third occurrence", key))
                doubles[key] = (row, x, y)
            else:
                index[key] = (row, x, y)
    print(f"\nCoordinate pair ratios: {len(index)} distinct, {len(doubles)} doubled")
    print("band type ratio top*factor top*factor /residual_gcd : primitive triples")
    found = set()
    overlaps = []
    for key, (b, u, v) in doubles.items():
        a, x, y = index[key]
        check(a != b and (y == a[4]) == (v == b[4]), (a, b))
        m, n = u // gcd(x, u), x // gcd(x, u)
        left = tuple(m * t for t in a)
        right = tuple(n * t for t in b)
        common = set(left) & set(right)
        check(common == {m*x, m*y} and len(set(left + right)) == 8, (a, b))
        # A third, different dilate cannot meet two of the six leftovers.
        for side, source in ((left, a), (right, b)):
            for i, j in combinations(sorted(set(side) - common), 2):
                k = ratio(i, j)
                check(k not in doubles and index[k][0] == source, k)
        for i in set(left) - common:
            for j in set(right) - common:
                check(ratio(i, j) not in index, (i, j))

        terms = [t for t in left[:4] + right[4:] if t not in common]
        terms.extend(-t for t in right[:4] + left[4:] if t not in common)
        hit = identity(terms)
        check(len(hit[0]) == 3 and hit not in found, hit)
        found.add(hit)
        kind = "ST" if y == a[4] else "SS"
        if kind == "ST":
            overlaps.extend(range(left[4], LIMIT + 1, left[4]))
        print(f"{half(a[4])}{half(b[4])} {kind} {key[0]}:{key[1]} "
              f"{a[4]}*{m} {b[4]}*{n} /{gcd(*terms)} : {hit[0]} = {hit[1]}")
        if m == n == 1:
            print(f"  raw: {a} and {b}")
    print("Shared-summand pairs by common top through 20M:", *sorted(overlaps))
    return found


def blocks(rows, size, mixed):
    """Unordered coordinate subsets, with one negative term for mixed signs."""
    for row in rows:
        parts = set()
        for roots in combinations(row, size):
            if not mixed:
                parts.add(roots)
                continue
            # Differences are oriented large minus small. For triples the
            # negative term can occupy any slot, including the largest.
            for i in range(1 if size == 2 else 3):
                rest = roots[:i] + roots[i + 1:]
                if roots[i] not in rest:
                    parts.add((-roots[i],) + rest)
        yield from parts


def value(block):
    return sum(x * abs(x)**3 for x in block)


# For each prime p = 1 mod 4, u^((p-1)/4) mod p is unchanged by
# multiplying a unit u by a fourth power. This only filters comparisons.
PRIMES = (13, 17, 29, 37, 41, 53, 61, 73, 89, 97, 101, 109, 113, 137)
TABLES = {p: bytes(pow(i, (p-1)//4, p) for i in range(p)) for p in PRIMES}


def signature(v):
    check(v != 0, "unexpected zero block")
    key = int(v < 0)
    for p, table in TABLES.items():
        unit = abs(v)
        while unit % p == 0:
            unit //= p
        key = (key << 8) | table[unit % p]
    return key


def compare(parts):
    entries = sorted((signature(value(b)), b) for b in parts)
    trivial = 0
    hits = []
    for _, group in groupby(entries, key=itemgetter(0)):
        for (_, a), (_, b) in combinations(group, 2):
            u, v = value(a), value(b)
            d = gcd(u, v)
            m = isqrt(isqrt(abs(v) // d))
            n = isqrt(isqrt(abs(u) // d))
            if m**4 * u != n**4 * v:
                continue
            sides = identity([m*x for x in a] + [-n*x for x in b])
            if sides[0] == sides[1]:
                trivial += 1
            else:
                hits.append(sides)
    return len(entries), trivial, hits


def block_scan(rows, expected):
    # Plant an unequal-scale control in both orientations, including
    # factors that vanish modulo some of the filtering primes.
    control = [((59, 158), (133, 134))]
    for a, b in [((59, 158), (133, 134)), ((-134, 158), (-59, 133))]:
        sample = [tuple(13*x for x in a), tuple(17*x for x in b)]
        check(compare(sample) == (2, 0, control), sample)
    print("\nSigned blocks: signs blocks trivial_matches nontrivial_matches")
    triples = []
    for signs in ("++", "-+", "+++", "-++"):
        size = len(signs)
        parts = blocks(rows, size, "-" in signs)
        if signs == "-++":
            # (-x,x,y) collapses to y^4. All such blocks are equivalent
            # up to scaling, so one sentinel tests for a residual 2+2.
            total, trivial, hits = compare(chain(parts, [(1,)]))
            total -= 1
            check(all(len(a) == 3 for a, b in hits), "mixed triple vs fourth power")
        else:
            total, trivial, hits = compare(parts)
        print(signs, total, trivial, len(hits))
        if size == 2:
            check(not hits and trivial == len(expected), signs)
        else:
            check(not trivial, signs)
            triples.extend(hits)
    check(sorted(triples) == sorted(expected), "block and ratio scans disagree")


if __name__ == "__main__":
    data = catalog()
    tops(data)
    shared(data)
    block_scan(data, joins(data))
