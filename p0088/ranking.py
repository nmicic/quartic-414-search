"""Reproduce the two-root candidate order, not the strict-cap decisions."""
from collections import Counter
from itertools import combinations_with_replacement
from math import prod

from .check import in_band, require, rows


def costs(q):
    # Count ordered residue pairs whose complement is itself a pair sum.
    powers = Counter(pow(x, 4, q) for x in range(q))
    pairs = Counter()
    for a, m in powers.items():
        for b, n in powers.items():
            pairs[(a+b) % q] += m*n
    return [sum(n for v, n in pairs.items() if (t-v) % q in pairs) for t in range(q)]


def core(d):
    for p in (2, 5):
        while d % p == 0:
            d //= p
    return d


def ranked(h, lo, hi, tables):
    d = min(range(lo, hi+1), key=core)
    k = core(d)
    scale = d // k
    choices = {}
    for a, b in combinations_with_replacement(range(10, 241, 10), 2):
        delta = a**4 + b**4
        if delta in choices or b >= k or not in_band(h, d, d**4 + scale**4 * delta):
            continue
        score = prod(t[(k**4+delta) % q] for q, t in tables.items())
        choices[delta] = (score, delta, (h, d, 0, scale*a, scale*b, scale, k, delta))
    require(len(choices) == 300, h)
    return [r for _, _, r in sorted(choices.values())]


if __name__ == "__main__":
    tests = {int(r["height"]): tuple(map(int, r.values())) for r in rows("two-roots-20m.csv")}
    tables = {q: costs(q) for q in (169, 17, 81, 49, 121, 841, 361, 529)}
    for omit in (None, 169):
        first = 0
        ranks = Counter()
        for r in rows("blocked-20m.csv"):
            h, lo, hi = (int(r[k]) for k in ("height", "first_root", "last_root"))
            menu = ranked(h, lo, hi, {q: t for q, t in tables.items() if q != omit})
            ranks[1 + menu.index(tests[h])] += 1
            _, _, _, a, b, s, _, _ = menu[0]
            first += 130*s in (a, b)
        print(f"Omit {omit}: 130 in {first}/{len(tests)} first choices; "
              f"{ranks[1]} published witnesses ranked first.")
