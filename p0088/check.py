"""Rebuild the pure-root census, then check the offset and first-location tables."""
import csv
import subprocess
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from itertools import combinations_with_replacement
from math import gcd, isqrt
from pathlib import Path

HERE = Path(__file__).resolve().parent
BUILD = HERE.parent / "build"

# Three positive roots and a zero, from Bernstein, section 9.
THREE = {
    422481: (95800, 217519, 414560),
    2813001: (673865, 1390400, 2767624),
    8707481: (1705575, 5507880, 8332208),
    12197457: (5870000, 8282543, 11289040),
    16003017: (4479031, 12552200, 14173720),
    16430513: (3642840, 7028600, 16281009),
}


def require(ok, label):
    if not ok:
        raise ValueError(label)


def rows(filename):
    with (HERE / filename).open(newline="") as src:
        yield from csv.DictReader(src)


def height(d):
    return d - 1 - isqrt((d*d - 1) // 2)


def first_root(h):
    return 2*h + isqrt(2*h*h) + 1


def census(tops, limit):
    require(limit == 20_000_000, "three-root list and coverage are for 20M only")
    for e, triple in THREE.items():
        require(0 < min(triple) <= max(triple) < e and gcd(e, *triple) == 1
                and sum(x**4 for x in triple) == e**4, e)
    bases = set(tops).union(THREE)
    marked = bytearray(limit + 1)
    for e in bases:
        marked[e::e] = b"\x01" * (limit // e)

    # Only a marked first root can delay a height. The last band may be partial.
    full, delayed = {}, {}
    later = 0
    for d, flag in enumerate(marked):
        if not flag:
            continue
        h = height(d)
        if not h or first_root(h) != d:
            continue
        if d <= 500_000:
            delayed[d] = h
        end = first_root(h+1) - 1
        if all(marked[d:end+1]):
            require(end <= limit, "unresolved partial band at the cutoff")
            full[h] = (d, end)
        else:
            later += 1
    count = height(limit)
    direct = count - later - len(full)
    require((direct, later, len(full)) == (5619795, 237923, 146), "census totals")
    require(len(delayed) == 3615, "500k census")
    listed = {}
    for row in rows("blocked-20m.csv"):
        h, lo, hi = (int(row[k]) for k in ("height", "first_root", "last_root"))
        divs = list(map(int, row["primitive_divisors_in_root_order"].split()))
        require(h not in listed and len(divs) == hi-lo+1 and all(
            e in bases and (lo+i) % e == 0 for i, e in enumerate(divs)), row)
        listed[h] = lo, hi
    require(listed == full, "fully blocked bands differ")
    print(f"Heights 1..{count:,}: {direct:,} direct, {later:,} later pure, {len(full)} offset only.")
    return full, delayed


def in_band(h, d, n):
    return d**4 < n < (d+1)**4 and 4*(d-h-1)**4 < n <= 4*(d-h)**4


def witnesses(full):
    targets = defaultdict(set)
    for name in ("offsets-20m.csv", "two-roots-20m.csv"):
        seen = set()
        for row in rows(name):
            h, d, a, b, c, scale, k, delta = map(int, row.values())
            require(h in full and h not in seen and full[h][0] <= d <= full[h][1], row)
            seen.add(h)
            require(0 <= a <= b <= c < d and scale > 0 and d == scale*k, row)
            if name.startswith("two-"):
                require(a == 0 < b < c, row)
            rest = scale
            for p in (2, 5):
                while rest % p == 0:
                    rest //= p
            n = d**4 + a**4 + b**4 + c**4
            small = k**4 + delta
            require(rest == 1 and n == scale**4 * small and in_band(h, d, n)
                    and k <= 12_000_000 and small % 5 == 1 and small < (k+1)**4, row)
            targets[h].add((k, delta))
        require(seen == full.keys(), name)
        print(f"{name}: {len(seen)} witness rows.")
    return targets


def delays(expected, replay):
    menu = defaultdict(list)
    for t in combinations_with_replacement(range(9), 3):
        menu[sum(v**4 for v in t)].append(t)
    offsets = {}
    for row in rows("delays-500000.csv"):
        h, d, u, n, distinct, repeated = map(int, list(row.values())[:6])
        require(d not in offsets and expected.get(d) == h and 0 < u <= 4096
                and n == d**4 + u and in_band(h, d, n), row)
        triples = [tuple(map(int, t.split(":"))) for t in row["optimal_triples"].split(";") if t]
        require(triples and sorted(triples) == menu[u] and distinct + repeated == len(triples)
                and distinct == sum(len(set(t)) == 3 for t in triples), row)
        earlier = []
        for item in row["earlier_blockers"].split(";"):
            if not item:
                continue
            s, roots = item.split("=")
            q = tuple(map(int, roots.split(":")))
            require(len(q) == 4 and 0 <= min(q) <= max(q) < d
                    and sum(x**4 for x in q) == d**4 + int(s), item)
            earlier.append(int(s))
        require(sorted(earlier) == sorted(s for s in menu if s < u), row)
        offsets[d] = u
    require(offsets.keys() == expected.keys(), "missing delayed first root")
    print(f"Through root 500,000: {len(offsets):,} delays, offsets {dict(sorted(Counter(offsets.values()).items()))}.")
    if replay:
        result = subprocess.run([BUILD / "first"], input="".join(f"{d}\n" for d in offsets),
                                check=True, text=True, stdout=subprocess.PIPE)
        found = [(int(r[0]), int(r[1])) for r in csv.reader(result.stdout.splitlines())]
        require(sorted(found) == sorted(offsets.items()), "first-offset replay differs")
        print("First-offset replay passed.")


def solve(pair):
    k, delta = pair
    expected = f"D={k} s={delta} n={k**4+delta} no representation with roots < D"
    for name in ("offset", "certify"):
        p = subprocess.run([BUILD / name, str(k), str(delta)], check=True,
                           capture_output=True, text=True)
        require(p.stdout.splitlines()[:1] == [expected], (name, pair, p.stdout))
    print(f"Both solvers exclude smaller roots for {k}^4 + {delta}.", flush=True)


def verify(tops, limit, args):
    full, delayed = census(tops, limit)
    targets = witnesses(full)
    delays(delayed, args.delays)
    if args.replay:
        if args.replay == "all":
            pairs = set.union(*targets.values())
        else:
            h = int(args.replay)
            require(h in targets, "choose a height in blocked-20m.csv")
            pairs = targets[h]
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            list(pool.map(solve, sorted(pairs)))
