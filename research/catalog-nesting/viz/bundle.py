"""Rebuild offline examples from the published catalog and small exact searches."""
import argparse
import json
import sys
from math import gcd, isqrt
from graph import analyze, scale, small, verify
from collections import Counter
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2]))
from src.common.catalog import published
from p0088.check import THREE

SOURCES = {
    "p4-20m": (4, 20_000_000),
    "p4-16m": (4, 16_000_000),
    "p4-14m": (4, 14_000_000),
    "p4-12m": (4, 12_000_000),
    "p2-small": (2, 32),
    "p3-small": (3, 80),
    "p4-small": (4, 360),
    "p5-small": (5, 150),
}


def safe_integer(text):
    value = int(text)
    if not 0 <= value < 2**53:
        raise ValueError(f"Outside the safe nonnegative JS integer range: {text}")
    return value


def validate(name, data):
    """Check the displayed identities and their consistency with saved totals."""
    p, limit = SOURCES[name]
    full = name.endswith("-small")
    scope = "exhaustive small enumeration" if full else "conditional on the pinned tables"
    if (data["p"], data["limit"], data["scope"]) != (p, limit, scope):
        raise ValueError("Wrong exponent, limit or scope")
    rules = {}
    for key, choices in data["rules"].items():
        top = safe_integer(key)
        if str(top) != key or not 1 <= top <= limit or not choices:
            raise ValueError(f"Invalid top {key}")
        if len(set(map(tuple, choices))) != len(choices):
            raise ValueError(f"Duplicate choice at {top}")
        for roots in choices:
            if (len(roots) != 4 or any(type(x) is not int for x in roots)
                    or not 0 <= roots[0] <= roots[1] <= roots[2] <= roots[3] < top
                    or sum(x**p for x in roots) != top**p):
                raise ValueError(f"Invalid split at {top}: {roots}")
        rules[top] = choices

    # Each excerpt includes the descendants of its displayed tops. The other
    # incoming edges and the population totals are available only in the census.
    depths = {}
    hub = data["shared_child"]
    parents = []
    for top, choices in sorted(rules.items()):
        children = {x for roots in choices for x in roots}
        depths[top] = 1 + max(depths.get(x, 0) for x in children)
        if hub["root"] in children:
            parents.append(top)
    hist = Counter({int(d): count for d, count in data["depth_histogram"].items()})
    visible = Counter(depths.values())
    tops, alternatives = data["distinct_tops"], data["alternatives"]
    visible_choices = sum(map(len, rules.values()))
    if (sum(hist.values()) != tops or data["counts"].get("nested", 0) != tops - hist[1]
            or visible - hist or visible_choices > alternatives
            or max(map(len, rules.values())) != data["max_choices"]
            or not set(data["examples"].values()) <= rules.keys()):
        raise ValueError("Inconsistent totals or missing example")
    if (not hub["root"] or hub["sample"] != parents[:5]
            or len(hub["sample"]) != min(hub["distinct_parents"], 5)
            or len(parents) > hub["distinct_parents"]):
        raise ValueError("Inconsistent parent sample")
    if full and (visible != hist or visible_choices != alternatives
                 or len(parents) != hub["distinct_parents"]):
        raise ValueError("Incomplete small snapshot")
    path = data["deepest_path"]
    if (len(path) != max(hist) + 1 or path[-1] in rules
            or any(not any(b in roots for roots in rules[a]) for a, b in zip(path, path[1:]))):
        raise ValueError("Invalid deepest path")


def lifted_shapes(identities):
    """Compare primitive quartic splits as quaternions of squared coordinates."""
    rays=set()
    closest=None
    counts=dict(primitive=0, repeated=0, fixed=0, square_images=0, square_components=0)
    for e,children in identities:
        verify(4,e,children,primitive=True)
        q=tuple(r*r for r in reversed(children))
        x,y,z,w=q
        image=tuple(sorted(map(abs,(x-y-z-w,x+y+z-w,x-y+z+w,x+y-z+w)),reverse=True))
        delta=abs(x+w-y-z)
        if (sum(i*i for i in image)!=4*e**4 or not delta%2 or
                (image==tuple(2*i for i in q))!=(delta==0)):
            raise ValueError(f"Bad lift at {e}")
        gaps=(x-y,y-z,z-w)
        rays.add(tuple(a//gcd(*gaps) for a in gaps))
        squares=sum(isqrt(a)**2==a for a in image)
        counts["primitive"]+=1
        counts["repeated"]+=len(set(q))!=4
        counts["fixed"]+=delta==0
        counts["square_components"]+=squares
        counts["square_images"]+=squares==4
        if closest is None or delta*closest["top"]**2 < closest["delta"]*e**2:
            closest=dict(top=e,roots=children,delta=delta)
    return dict(**counts,distinct_rays=len(rays),closest=closest)


def snapshot(name, catalog):
    p, limit = SOURCES[name]
    if name.endswith("-small"):
        data = analyze(p, small(p, limit), include_all=True)
        data.update(limit=limit, scope="exhaustive small enumeration")
    else:
        identities = [(e, roots) for e, roots in catalog if e <= limit]
        extra = [353, 5463, 7461, 31127, 118881, 124609, 325193, 5640243,
                 422481, 482967, 1689924, 2429461, 10496817, 12197457]
        if limit >= 16_000_000:
            shapes = lifted_shapes(identities)
            extra.append(shapes["closest"]["top"])
        data = analyze(p, scale(p, identities, limit), extra=extra)
        if limit >= 16_000_000:
            data["shapes"] = shapes
        data.update(limit=limit, scope="conditional on the pinned tables",
                    zero_root_tops=[e for e in THREE if e <= limit])
    return data


def build():
    catalog = [(e, (a, b, c, d)) for e, a, b, c, d in published()]
    catalog.extend((e, (0, *roots)) for e, roots in THREE.items())
    parts = []
    for name in SOURCES:
        text = json.dumps(snapshot(name, catalog), separators=(",", ":"))
        validate(name, json.loads(text, parse_int=safe_integer))
        parts.append(f'  "{name}": ' + text)
    return ("// Generated by bundle.py from the public 20M catalog and small scans.\n"
            "window.SNAPSHOTS = {\n" + ",\n".join(parts) + "\n};\n").encode("utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="compare without writing")
    args = parser.parse_args()
    output = HERE / "snapshots.js"
    payload = build()
    if args.check:
        if not output.is_file() or output.read_bytes() != payload:
            raise SystemExit("Missing or stale snapshots.js. Run python3 -B bundle.py.")
    else:
        output.write_bytes(payload)
    print(f"{output.name} matches all {len(SOURCES)} snapshots.")


if __name__ == "__main__":
    main()
