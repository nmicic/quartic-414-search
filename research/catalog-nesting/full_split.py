#!/usr/bin/env python3
"""Verify the primitive-top construction in PROOF.md without the catalog."""
from fractions import Fraction as Q
from math import gcd, isqrt, lcm


SEED = (-9429145, 9511740, -5884542, 6325290, 11723519)
# In coordinate order: prime target, inner row, return time, hit time.
HITS = (
    (17519, (1220, 8495, 13060, 15644), 3492, 1368),
    (149111, (41140, 95885, 110150, 126952), 74362, 31600),
    (106727, (15950, 29240, 32561, 106330), 7656, 4908),
    (81157, (10010, 30532, 49850, 77635), 2932, 2164),
)
N = 5028081993684


def require(ok, label):
    if not ok:
        raise ValueError(label)


def check_row(roots, target):
    require(len(roots) == 4, "wrong arity")
    require(all(roots) and target > 0 and gcd(*roots) == 1, "nonprimitive or zero")
    require(sum(x**4 for x in roots) == target**4, "bad fourth powers")


# The first placement of ../cube-families/verify_9_7.py, with unshifted t.
a, b, c, d, e = SEED
k = Q(9, 7)
s0, q0 = k + Q(b+c, a), Q(b-c, a)
h = Q(b+c+d, a) / s0
u, v = h-1, k**3*h
A = 2*(1-u**4+v**4)
B = 8*(-k-k*u**3+v**3)
C = 12*(k*k*(1-u*u)+v**2)
D0 = (3*(s0-k)**2+q0**2)/(2*s0)
t0 = (2*A*s0+B)/(2*D0)
w0 = q0*(t0**2-A)


def chart(t):
    R = D0-t*s0
    L = t*t-A
    S = B-2*t*R-s0*L
    Y = t*S+R*L
    P = S-k*L
    return 2*L, P, 2*(k*L+u*S), 2*(L+v*S), 2*S*Y-3*P**2


def cover(t):
    return chart(t)[-1]


def check_chart(F):
    # Eliminate w^2 = F(t) in the fourth powers. Degree <= 8, so nine
    # rational evaluations also check the identity as a polynomial.
    for t in range(-4, 5):
        x, m, z, top, f = chart(t)
        require(f == sum(c*t**i for i, c in enumerate(F)), "interpolation")
        require(x**4+2*(m**4+6*m*m*f+f*f)+z**4 == top**4, "quartic lift")
    x, m, z, top, _ = chart(t0)
    require(x and (x, m+w0, m-w0, z, top) == tuple(r*x/a for r in SEED), "seed lift")


def coefficients():
    f0 = cover(0)
    odd = (cover(1)-cover(-1))/2
    even = (cover(1)+cover(-1))/2-f0
    f4 = ((cover(2)+cover(-2))/2-f0-4*even)/12
    f3 = ((cover(2)-cover(-2))/4-odd)/3
    return f0, odd-f3, even-f4, f3, f4


def reduce(q, p):
    return q.numerator * pow(q.denominator, -1, p) % p


def point_count(F, p):
    # Check good reduction and include *both* charts of the double cover.
    m, l, j, i, g = coeff = [reduce(q, p) for q in F]
    I = 12*g*m-3*i*l+j*j
    J = 72*g*j*m+9*i*j*l-27*g*l*l-27*i*i*m-2*j**3
    require(g and (4*I**3-J**2) % p, "bad reduction")
    squares = [w*w % p for w in range(p)]
    return squares.count(g) + sum(
        squares.count(sum(f*t**n for n, f in enumerate(coeff)) % p) for t in range(p)
    )


def cycle(F, p, period, hit):
    """Every inverse must exist, even after the hit, up to return to P0."""
    for q in (k, u, v, A, B, D0, s0):
        require(q.denominator % p, "chart denominator")
    f0, f1, f2, f3, f4 = [reduce(q, p) for q in F]
    t, w = start = (reduce(t0, p), reduce(w0, p))
    for step in range(period):
        require((w*w-f0-t*(f1+t*(f2+t*(f3+t*f4)))) % p == 0, "off curve")
        if step == hit:
            x, m, z, top, _ = chart(t)
            vector = (x, m+w, m-w, z, top)
        inv = pow(2*w, -1, p)
        slope = (f1+t*(2*f2+t*(3*f3+4*f4*t)))*inv % p
        bend = (f2+t*(3*f3+6*f4*t)-slope*slope)*inv % p
        r = (f3+4*f4*t-2*slope*bend)*pow(bend*bend-f4, -1, p) % p
        t, w = (t+r) % p, (w+r*(slope+bend*r)) % p
    require((t, w) == start, "no return")
    return tuple(reduce(q, p) for q in vector)


def main():
    check_row(SEED[:4], e)
    require(e-a == k**3*(b+c+d) and v != 0, "seed placement")
    require(D0**2 == A*s0**2+B*s0+C and w0 and w0**2 == cover(t0), "seed chart")
    F = coefficients()
    require(F[4] < 0, "expected a negative quartic leading coefficient")
    check_chart(F)
    require([point_count(F, p) for p in (17, 29)] == [16, 21], "point counts")
    require(len(HITS) == len({p for p, *_ in HITS}) == 4, "need four distinct primes")
    ratio, modulus = 0, 1
    for i, (p, inner, period, hit) in enumerate(HITS):
        require(p > 2 and all(p % j for j in range(2, isqrt(p)+1)), "not an odd prime")
        check_row(inner, p)
        require(min(inner) > 0 and N % period == hit, "hit index or sign")
        roots = cycle(F, p, period, hit)
        require(roots[i] == 0 and roots.count(0) == 1, "wrong zero coordinate")
        if i:
            # Accumulate E / first root at the three primes where it is a unit.
            residue = roots[-1] * pow(roots[0], -1, p) % p
            ratio += modulus * ((residue-ratio)*pow(modulus, -1, p) % p)
            modulus *= p
        # Avoid dividing by p itself. Every pair of leaves occurs together
        # among the twelve checked modulo another prime.
        squares = {
            (roots[j]*x*pow(q, -1, p))**2 % p
            for j, (q, row, _, _) in enumerate(HITS) if i != j for x in row
        }
        require(len(squares) == 12 and 0 not in squares, "leaf collision")
        print(f"mod {p}: return {period}, hit {hit}, vector {roots}")
    first = HITS[0][0]
    bound = 20_000_000
    require(all(min(x*ratio % modulus, -x*ratio % modulus) > bound
                for x in range(first, bound+1, first)), "possible small target")
    print(f"E / first root = {ratio} mod {modulus}; |E| > {bound}")
    stride = lcm(*(period for _, _, period, _ in HITS))
    print(f"PASS: n = {N} + {stride} j, j >= 0; four splits, 16 distinct leaves")


if __name__ == "__main__":
    main()
