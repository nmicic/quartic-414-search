#!/usr/bin/env python3
"""Check a^4+b^4+c^4+d^4=e^4 and 125(e-a)=27(b+c+d) with signed roots."""
import argparse
from itertools import product
from math import gcd, isqrt
from pathlib import Path
from typing import NamedTuple


# MathOverflow, https://mathoverflow.net/q/515455/88524, table row 63. Keep the signs.
MR_SEED = (
    6214055514363460635662277724212213227799603076,
    4401817864091824284631155913006108077402758700,
    3492398902524010879566685691799933449736157920,
    -4349694782462131107947288554302710777544241245,
    6979672262940660711812397183120932669712052957,
)


class Recovery(NamedTuple):
    H: int
    T: int
    c: int
    d: int


def exact_root(n, name):
    if n < 0:
        raise ValueError(f"negative {name}^2")
    root = isqrt(n)
    if root * root != n:
        raise ValueError(f"nonintegral {name}")
    return root


def recover_pair(s, fourths):
    """Invert s=c+d and fourths=c^4+d^4, choosing c >= d, not |c| >= |d|."""
    # H=c^2+cd+d^2 is nonnegative, and T=|c-d|.
    twice_h2 = fourths + s**4
    if twice_h2 % 2:
        raise ValueError("nonintegral H^2")
    H = exact_root(twice_h2 // 2, "H")
    T = exact_root(4*H - 3*s*s, "T")
    if (s + T) % 2:
        raise ValueError("nonintegral pair")
    c, d = (s + T) // 2, (s - T) // 2
    if c + d != s or c**4 + d**4 != fourths:
        raise ValueError("pair does not reproduce sum and fourth powers")
    return Recovery(H, T, c, d)


def reconstruct(e, t, b):
    """Algebraic reconstruction; does not impose primitivity or a sign on b."""
    if e <= 0 or t <= 0:
        raise ValueError("expected positive e and t")
    a = e - 27*t
    return recover_pair(125*t - b, e**4 - a**4 - b**4)


def verify(a, b, c, d, e):
    """Check a primitive signed tuple directly and by reconstruction."""
    if e <= 0 or not all((a, b, c, d)):
        raise ValueError("expected positive e and nonzero summands")
    if gcd(a, b, c, d, e) != 1:
        raise ValueError("not primitive")
    t, rem = divmod(e - a, 27)
    if rem or t <= 0 or b + c + d != 125*t:
        raise ValueError("failed signed 3/5 relation")
    if a**4 + b**4 + c**4 + d**4 != e**4:
        raise ValueError("failed fourth-power identity")
    pair = reconstruct(e, t, b)
    if (pair.c, pair.d) != (max(c, d), min(c, d)):
        raise ValueError("signed pair mismatch")
    return t, pair


def holder_limit(max_e):
    """Greatest positive t passing Holder for some e <= max_e, or zero."""
    if max_e < 1:
        raise ValueError("expected positive max_e")
    # After division by t^4 the left side increases strictly with e/t.
    # Thus test at max_e and bisect; 27*t >= 2*max_e cannot pass.
    lo, hi = 0, 2*max_e // 27 + 1
    while hi - lo > 1:
        t = (lo + hi) // 2
        if 27 * (max_e**4 - (max_e - 27*t)**4) >= (125*t)**4:
            lo = t
        else:
            hi = t
    return lo


def odd_prime_sieve(limit):
    """Keep 1..limit with v_p(t) divisible by 4 for every prime p = 5 mod 6."""
    keep = bytearray([0]) + bytearray([1])*limit
    for p in range(5, limit + 1, 6):
        # Every composite 5 mod 6 has a smaller 5 mod 6 prime factor
        # to an odd power, so it has already been crossed out.
        if not keep[p]:
            continue
        fourth = p**4
        for n in range(p, limit + 1, p):
            # The quotient was processed earlier, including by this prime.
            keep[n] = keep[n // fourth] if n % fourth == 0 else 0
    return keep


def t_counts(max_e):
    """Holder total and (before, after odd-prime filter) per allowed v2."""
    limit = holder_limit(max_e)
    keep = odd_prime_sieve(limit)
    counts = {}
    for v in range(limit.bit_length()):
        if v not in (0, 1) and v % 4 != 3:
            continue
        step = 1 << v
        group = keep[step::2*step]
        counts[v] = len(group), group.count(1)
    return limit, counts


def signed_matches(row):
    """One witness per signed placement, modulo permutations of b,c,d."""
    *roots, e = row
    seen = set()
    for i, root in enumerate(roots):
        others = roots[:i] + roots[i+1:]
        for a in (root, -root):
            t, rem = divmod(e - a, 27)
            if rem or t <= 0:
                continue
            for triple in product(*[(x, -x) for x in others]):
                if sum(triple) != 125*t:
                    continue
                witness = (a, *sorted(triple), e)
                if witness not in seen:
                    verify(*witness)
                    seen.add(witness)
                    yield witness


def catalog_20m():
    """Check all signs and distinguished summands of the 20M catalog."""
    import sys
    sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
    from src.common.catalog import published

    for e, a, b, c, d in published():
        yield a, b, c, d, e


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command")
    commands.add_parser("seed", help="verify the MR seed (default)")
    check = commands.add_parser("verify", help="verify a primitive signed tuple")
    for name in "abcde":
        check.add_argument(name, type=int)
    recover = commands.add_parser("reconstruct", help="recover signed c,d from e,t,b")
    for name in "etb":
        recover.add_argument(name, type=int)
    counts = commands.add_parser("counts", help="count t passing necessary conditions")
    counts.add_argument("max_e", type=int, nargs="?", default=100_000_000)
    commands.add_parser("catalog", help="check the pinned local 20M catalog")
    args = parser.parse_args()
    try:
        if args.command == "counts":
            limit, groups = t_counts(args.max_e)
            print(f"max_e={args.max_e} holder={limit}")
            for v, (before, after) in groups.items():
                print(f"v2={v} before={before} after={after}")
            print(f"after_v2={sum(n for n, _ in groups.values())} "
                  f"after_odd_primes={sum(n for _, n in groups.values())}")
        elif args.command == "catalog":
            rows, hits = 0, []
            for row in catalog_20m():
                rows += 1
                hits.extend(signed_matches(row))
            for witness in hits:
                print(*witness)
            print(f"rows={rows} matches={len(hits)}")
        else:
            if args.command == "reconstruct":
                e, t, b = args.e, args.t, args.b
                pair = reconstruct(e, t, b)
                row = (e - 27*t, b, pair.c, pair.d, e)
            elif args.command == "verify":
                row = (args.a, args.b, args.c, args.d, args.e)
            else:
                row = MR_SEED
            t, pair = verify(*row)
            print("verified", *row)
            print(f"t={t} H={pair.H} T={pair.T}")
            print(f"recovered c={pair.c} d={pair.d} (c >= d)")
    except (ValueError, OSError) as exc:
        parser.exit(1, f"error: {exc}\n")


if __name__ == "__main__":
    main()
