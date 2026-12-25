#!/usr/bin/env python3
"""Exact certificate for the three placements of a single k=9/7 seed."""
from fractions import Fraction as Q
from math import gcd, isqrt, lcm

SEED = (-9429145, 9511740, -5884542, 6325290, 11723519)
K = Q(9, 7)
# d -> (prime and expected count at each reduction, generated target length)
CASES = {
    6325290: ((17, 16), (29, 21), 107),
    9511740: ((17, 16), (41, 35), 130),
    -5884542: ((17, 24), (23, 23), 131),
}


def require(ok, label):
    if not ok:
        raise ValueError(label)


def verify(row):
    a, b, c, d, e = row
    require(all(row) and e > 0 and gcd(*row) == 1, "not primitive or nonzero")
    require(sum(x**4 for x in row[:4]) == e**4, "fourth powers")
    require(343*(e-a) == 729*(b+c+d), "signed relation")


def reduction(F, prime):
    # The binary quartic has nonzero discriminant iff 4 I^3 - J^2 != 0
    # in the specified characteristics (>3). F is stored constant first.
    e, d, c, b, a = coeff = [
        x.numerator * pow(x.denominator, -1, prime) % prime for x in F
    ]
    I = 12*a*e - 3*b*d + c*c
    J = 72*a*c*e + 9*b*c*d - 27*a*d*d - 27*b*b*e - 2*c**3
    require(a and (4*I**3-J**2) % prime, "singular or degree drop")
    squares = [w*w % prime for w in range(prime)]
    infinity = squares.count(a)
    affine = sum(squares.count(sum(x*t**j for j, x in enumerate(coeff)) % prime)
                 for t in range(prime))
    print(f"  mod {prime}: F={coeff}; {affine} affine + {infinity} infinity")
    return affine + infinity


def placement(row):
    verify(row)
    a, b, c, d, e = row
    # Shift to s=p+k, so Z=k+u*s and E=1+v*s. The numerator has
    # zero constant and linear terms, making the conic explicit.
    k = K
    s0, q0 = k + Q(b+c, a), Q(b-c, a)
    h = Q(b+c+d, a) / s0
    u, v = h-1, k**3*h
    A = 2*(1-u**4+v**4)
    B = 8*(-k-k*u**3+v**3)
    C = 12*(k*k*(1-u*u)+v**2)
    D0 = (3*(s0-k)**2+q0**2)/(2*s0)
    require(D0 and D0**2 == A*s0**2+B*s0+C, "seed conic")
    require(k+u*s0 == Q(d, a) and 1+v*s0 == Q(e, a), "seed coordinates")

    def line(t):
        # D=t*s+R. Vieta's sum of the two s-roots yields s=S/L.
        R = D0-t*s0
        L = t**2-A
        S = B-2*t*R-s0*L
        return S, t*S+R*L, L

    def cover(t):
        S, Y, L = line(t)
        return 2*S*Y-3*(S-k*L)**2

    t0 = (2*A*s0+B)/(2*D0)
    w0 = q0*(t0**2-A)
    require(w0 and cover(t0) == w0**2, "two distinct seed points")
    print(f"d={d} h={h} t0={t0}")
    # Interpolate F(t0+r) at r=0, +/-1, +/-2. Translation preserves the
    # curve over Q. Use this shifted chart also for the local certificates.
    f0 = w0*w0
    even = (cover(t0+1)+cover(t0-1))/2 - f0
    odd = (cover(t0+1)-cover(t0-1))/2
    f4 = ((cover(t0+2)+cover(t0-2))/2-f0-4*even)/12
    f3 = ((cover(t0+2)-cover(t0-2))/4-odd)/3
    f2, f1 = even-f4, odd-f3
    F = (f0, f1, f2, f3, f4)
    require(all(cover(t0+r) == sum(x*r**i for i, x in enumerate(F))
                for r in range(-3, 4)), "interpolation")
    (p, m), (q, n), digits = CASES[d]
    require(reduction(F, p) == m and reduction(F, q) == n, "point count")
    require(gcd(m, n) == 1 and n % p and m % q, "torsion test")

    # A parabola meeting the quartic to order >=3 at the seed gives
    # the remaining intersection by solving a linear equation.
    slope = f1/(2*w0)
    quad = (f2-slope**2)/(2*w0)
    r = (f3-2*slope*quad)/(quad**2-f4)
    W = w0+slope*r+quad*r*r
    S, Y, L = line(t0+r)
    require(r and S and L and W**2 == cover(t0+r), "additional point")
    require(Y**2 == A*S**2+B*S*L+C*L**2, "second conic point")
    coords = (Q(1), (S-k*L+W)/(2*L), (S-k*L-W)/(2*L), k+u*S/L, 1+v*S/L)
    den = lcm(*(x.denominator for x in coords))
    nums = [int(x*den) for x in coords]
    factor = gcd(*nums) * (1 if nums[-1] > 0 else -1)
    result = tuple(x//factor for x in nums)
    verify(result)
    require(len(str(result[-1])) == digits, "unexpected size")
    print(f"  generated {digits}-digit target; (a,b,c,d,e):", *result, sep="\n")
    return result


def full_band(tops):
    """Align the four scaled identities in one complete B(d) band."""
    residue, period = 0, 1
    for i, top in enumerate(tops):
        require(gcd(period, top) == 1, "shared factor in targets")
        residue += period*((-i-residue)*pow(period, -1, top) % top)
        period *= top
    start = residue + 5*period
    require(len(str(start)) == 375, "unexpected size of the aligned band start")
    require(all((start+i) % top == 0 for i, top in enumerate(tops)), "CRT")

    def height(d):
        return d-1-isqrt((d*d-1)//2)

    h = height(start)
    require([height(start+i)-h for i in range(-1, 5)] == [-1,0,0,0,0,1], "band")
    print(f"Four pairwise coprime targets; aligned start D={start}")


if __name__ == "__main__":
    a, b, c, d, e = SEED
    examples = [placement((a, *middle, e)) for middle in ((b,c,d), (c,d,b), (d,b,c))]
    require(len({e, *(r[-1] for r in examples)}) == 4, "repeated target")
    full_band([e] + [r[-1] for r in examples])
    print("PASS: three placements of one seed; three distinct additional targets.")
