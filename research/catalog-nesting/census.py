#!/usr/bin/env python3
"""Exact nested positive fourth-power decompositions in the 20M catalog."""
import argparse
import sys
from collections import Counter, defaultdict
from itertools import chain, combinations_with_replacement, product
from math import comb, gcd, prod
from pathlib import Path
from typing import NamedTuple

from full_split import HITS, SEED, check_row, require


sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from src.common.catalog import published

OLD = 10_000_000
LIMIT = 2*OLD


class Rule(NamedTuple):
    e: int
    roots: tuple

    def at(self, x):
        scale, rem = divmod(x, self.e)
        require(not rem and scale > 0, "bad scale")
        return tuple(scale*y for y in self.roots)


def load():
    rules = [Rule(e, (a, b, c, d)) for e, a, b, c, d in published()]
    require(Rule(SEED[-1], tuple(sorted(map(abs, SEED[:4])))) in rules, "missing seed")
    require(all(Rule(p, roots) in rules for p, roots, _, _ in HITS), "missing inner row")
    return sorted(rules)


class Tree(NamedTuple):
    leaves: tuple
    depth: int
    steps: tuple  # (target, primitive rule) in preorder
    branches: int  # children of the root actually expanded


def options(x, index):
    yield Tree((x,), 0, (), 0)
    for row in index.get(x, ()):
        yield from expand(x, row, index)


def expand(x, row, index):
    roots = row.at(x)
    if not any(y in index for y in roots):
        yield Tree(roots, 1, ((x, row),), 0)
        return
    # One multiset of subtrees per equal-sibling group, not m labelled slots.
    groups = (combinations_with_replacement(options(y, index), m)
              for y, m in Counter(roots).items())
    for chosen in product(*groups):
        children = tuple(chain.from_iterable(chosen))
        leaves = tuple(sorted(y for child in children for y in child.leaves))
        steps = ((x, row),) + tuple(s for child in children for s in child.steps)
        yield Tree(leaves, 1+max(t.depth for t in children), steps,
                   sum(t.depth > 0 for t in children))


def check_siblings():
    # Outside the census bound: give only the repeated root a stop/split
    # choice. Splitting exactly one copy must occur once, not twice.
    top = Rule(325193, (110135, 244580, 244580, 249568))
    inner = Rule(353, (30, 120, 272, 315))
    for row in (top, inner):
        check_row(row.roots, row.e)
    trees = expand(top.e*inner.e, top, {244580*inner.e: [inner]})
    require([t.branches for t in trees] == [0, 1, 2], "equal siblings")


def classify(tree, counts, records):
    leaves, depth, steps, branches = tree
    x, row = steps[0]
    require(len(leaves) == 1+3*len(steps) and sum(y**4 for y in leaves) == x**4,
            "flattened equation")
    reduced = gcd(*leaves) == 1
    primitive = row.e == x
    require(not primitive or reduced, "primitive top lost gcd")
    tags = ["all"]
    if primitive:
        tags.append("primitive top")
        records.setdefault(f"first {branches} expanded (primitive top)", tree)
        if all(y == r.e for y, r in steps):
            tags.append("all nodes primitive")
    for tag in tags:
        for metric, value in (("depth", depth), ("leaves", len(leaves))):
            if value > counts["max", tag, metric]:
                counts["max", tag, metric] = value
                band = "1..10M" if x <= OLD else "10M+1..20M"
                records[f"{band} {tag} max {metric}"] = tree
    if "all nodes primitive" in tags and depth >= 3:
        tags.append("all nodes primitive, depth >= 3")
    if reduced:
        tags.append("primitive leaves")
    new_inner = any(r.e > OLD for _, r in steps[1:])
    if row.e <= OLD and not new_inner:
        tags.append("old rules only")
    if new_inner:
        tags.append("extension inside")
    if branches == 4 and depth == 2:
        tags.append("full")
        records.setdefault("first full", tree)
        if reduced:
            tags.append("full primitive leaves")
            if len(set(leaves)) == 16:
                records.setdefault("first full distinct", tree)
            if len({r for _, r in steps[1:]}) == 4:
                tags.append("four different inner rows, primitive leaves")
                records.setdefault("first four different inner rows", tree)
        if new_inner:
            tags.append("full extension inside")
            records.setdefault("first full extension inside", tree)
    return tags


def census(rules):
    index = defaultdict(list)
    for row in rules:
        for x in range(row.e, LIMIT+1, row.e):
            index[x].append(row)
    totals = {}  # number of options including stop, by target
    stats = (Counter(), Counter())
    rescaled = Counter()
    records = {}
    for x in sorted(index):
        counts = stats[x > OLD]
        counts["targets"] += 1
        totals[x] = 1
        flats = defaultdict(set)  # discard as soon as the target changes
        reduced_trees = 0
        for row in index[x]:
            roots = row.at(x)
            primitive = row.e == x
            available = sum(y in index for y in roots)
            counts["available", primitive, available] += 1
            if not available:
                totals[x] += 1
                continue
            expected = prod(comb(totals.get(y, 1)+m-1, m) for y, m in Counter(roots).items())
            totals[x] += expected
            deepest = 1
            actual = 0
            for tree in expand(x, row, index):
                actual += 1
                if tree.depth == 1:
                    continue
                deepest = max(deepest, tree.depth)
                tags = classify(tree, counts, records)
                reduced_trees += "primitive leaves" in tags
                for tag in tags:
                    counts["trees", tag] += 1
                    flats[tag].add(tree.leaves)
            require(actual == expected, f"multiset count at {x}, {row}")
            counts["deepest", primitive, deepest] += 1
        for tag, values in flats.items():
            counts["flats", tag] += len(values)
            counts["targets", tag] += 1
        added = flats["all"] - flats["old rules only"]
        counts["added"] += len(added)
        if added:
            counts["added full"] += len(added & flats["full"])
        if reduced_trees:
            for bound in (OLD, LIMIT):
                rescaled["trees", bound] += (bound//x)*reduced_trees
                rescaled["flats", bound] += (bound//x)*len(flats["primitive leaves"])
    # Every common divisor of the leaves divides all ancestors, and scaling
    # the whole tree by any factor up to bound//x preserves the rules.
    for kind in ("trees", "flats"):
        require(rescaled[kind, OLD] == stats[0][kind, "all"], "10M scale closure")
        require(rescaled[kind, LIMIT] == sum(s[kind, "all"] for s in stats), "20M scale closure")
    return stats, records


def report(stats, records, show):
    for band, c in enumerate(stats):
        print(f"\n{band*OLD+1}..{(band+1)*OLD}, {c['targets']} splittable targets")
        for prim in (True, False):
            print("primitive top" if prim else "scaled top",
                  "available 0..4:", [c["available", prim, i] for i in range(5)],
                  "max depths 2..6:", [c["deepest", prim, i] for i in range(2, 7)])
        print(f"{'nested only':45}  targets    trees    flats")
        for tag in sorted(key[1] for key in c if key[0] == "trees"):
            print(f"{tag:45} {c['targets', tag]:8} {c['trees', tag]:8} {c['flats', tag]:8}")
        print("flats beyond old rules:", c["added"], "including full:", c["added full"])
    for label, t in records.items():
        print(f"{label}: {t.steps[0][0]} (depth {t.depth}, {len(t.leaves)} leaves)")
        if show:
            for target, row in t.steps:
                print(f"  {target} = {target//row.e} * {row.e} -> {row.at(target)}")
            print(f"  leaves: {t.leaves}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--show", action="store_true", help="print record certificates")
    args = parser.parse_args()
    check_siblings()
    report(*census(load()), args.show)
