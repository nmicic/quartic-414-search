"""Exact four-like-power splits. All roots and powers are Python integers."""
from collections import Counter, defaultdict
from math import gcd


def verify(p, e, children, primitive=False):
    if (p < 2 or e < 1 or len(children) != 4 or
            not 0 <= children[0] <= children[1] <= children[2] <= children[3] < e or
            sum(x**p for x in children) != e**p or
            (primitive and gcd(e, *children) != 1)):
        raise ValueError(f"Bad split: p={p}, e={e}, children={children}")


def small(p, limit):
    """Meet in the middle: enumerate every sorted tuple including zero and repeats."""
    if not (2 <= p <= 32 and 1 <= limit <= 500):
        raise ValueError("use 2 <= p <= 32 and 1 <= limit <= 500")
    powers = [x**p for x in range(limit+1)]
    pairs = defaultdict(list)
    rules = {}
    for e in range(1, limit+1):
        for x in range(e):
            pairs[powers[x]+powers[e-1]].append((x,e-1))
        options = []
        for d in range(e):
            for c in range(d+1):
                rest = powers[e] - powers[d] - powers[c]
                if rest < 0:
                    break
                for a,b in pairs.get(rest, ()):
                    if b <= c:
                        options.append((a,b,c,d))
        if options:
            rules[e] = sorted(options)
    return rules


def scale(p, identities, limit):
    rules = defaultdict(list)
    for e, children in identities:
        verify(p,e,children,primitive=True)
        for k in range(1,limit//e+1):
            rules[e*k].append(tuple(k*x for x in children))
    return {e: sorted(options) for e,options in sorted(rules.items())}


def analyze(p, rules, extra=(), include_all=False):
    """Maximum path length across alternatives. A terminal has depth zero."""
    depth = {}
    incoming = Counter()
    histogram = Counter()
    first = {}
    counts = Counter()
    longest = {}
    widest = 0
    for e, options in sorted(rules.items()):
        if not options or len(options)!=len(set(options)):
            raise ValueError(f"empty or repeated split at {e}")
        flags = set()
        for t in options:
            verify(p,e,t)
            if 0 in t:
                flags.add("zero")
            if len(set(t)) < 4:
                flags.add("repeated_child")
            if all(x in rules for x in t):
                flags.add("all_children_split")
            if all(x not in rules for x in t):
                flags.add("terminal_split")
        if len(options)>1:
            flags.add("multiple_choices")
        if len({t for t in options if gcd(e,*t)==1})>1:
            flags.add("multiple_primitive_choices")
        if len(options)>widest:
            widest = len(options)
            first["most_choices"] = e
        children = {x for t in options for x in t if x}
        incoming.update(children)
        child = max(children, key=lambda x:(depth.get(x,0),-x))
        longest[e] = child
        depth[e] = 1+depth.get(child,0)
        histogram[depth[e]] += 1
        first.setdefault("depth_"+str(depth[e]),e)
        if depth[e]>1:
            flags.add("nested")
        for flag in sorted(flags):
            first.setdefault(flag,e)
            counts[flag]+=1
    # Incoming counts refer to distinct parents, not occurrences of a child.
    for e,t in sorted(rules.items()):
        if not incoming[e] and len(t)==1 and depth[e]==1:
            first.setdefault("single_terminal_top",e)
            counts["single_terminal_top"]+=1
        if not incoming[e] and len(t)==1 and all(
            x and incoming[x]==1 and x not in rules for x in t[0]
        ):
            first.setdefault("isolated_split",e)
            counts["isolated_split"]+=1
    path = []
    if depth:
        x = first["depth_"+str(max(depth.values()))]
        while x in rules:
            path.append(x)
            x = longest[x]
        path.append(x)
    top = min(incoming,key=lambda x:(-incoming[x],x),default=None)
    parents = [e for e in sorted(rules) if any(top in t for t in rules[e])][:5] if top else []
    stack = list(set(first.values()) | set(extra) | set(parents))
    if include_all:
        stack.extend(rules)
    subset = {}
    while stack:
        e = stack.pop()
        if e not in rules or e in subset:
            continue
        subset[e] = rules[e]
        for t in rules[e]:
            stack.extend(t)
    return dict(p=p, distinct_tops=len(rules), alternatives=sum(map(len,rules.values())),
                counts=dict(counts),depth_histogram=dict(sorted(histogram.items())),
                examples=first, deepest_path=path, max_choices=widest,
                shared_child=dict(root=top,distinct_parents=incoming[top],sample=parents),
                rules=dict(sorted(subset.items())))
