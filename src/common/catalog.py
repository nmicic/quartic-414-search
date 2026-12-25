"""Canonical CSV validation shared by search, audit and research tools."""
import csv
import hashlib
import io
from math import gcd
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HEADER = "a,b,c,d,e\n"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def eligible(n):
    return n - n//2 - n//5 + n//10


def parse(data, lo, hi):
    rows = csv.reader(io.StringIO(data.decode("ascii")))
    if next(rows, []) != HEADER.strip().split(","):
        raise ValueError("invalid CSV header")
    found = []
    for row in rows:
        a, b, c, d, e = map(int, row)
        if not (lo <= e <= hi and 0 < a <= b <= c <= d < e and
                a**4 + b**4 + c**4 + d**4 == e**4 and gcd(a, b, c, d, e) == 1):
            raise ValueError(f"invalid tuple: {row}")
        found.append((e, a, b, c, d))
    if found != sorted(set(found)):
        raise ValueError("duplicates or out of order")
    return found


def published():
    """Canonical (e, a, b, c, d) rows of the 20M release."""
    data = (ROOT / "data/primitive-20m.csv").read_bytes()
    if sha(data) != "959358ad6e67da0e0762c049cb9a0855eb84542ba43e04f1f25e918a91360cbd":
        raise ValueError("unexpected 20M catalog")
    return parse(data, 1, 20_000_000)
