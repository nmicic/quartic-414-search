# Two fixed ratios in the (4,1,4) catalog

[Veselovac's answer](https://math.stackexchange.com/a/5146852)
asks for a third parameter on either of two surfaces. We recover the four
published points, with **no additional point in the 20M files**. More
importantly, the argument below rules out getting infinitely many rational
points from **any one rational plane** on either surface, independently of
the files. It does not settle the third-point question.

## Bounded result

Choose **any** summand with ratio `p/q` to the target, not necessarily the
largest. Write the row, before sorting, as `(5X,5Y,5Z,pt,qt)`. Then

    X^4 + Y^4 + Z^4 = N t^4,     N = (q^4 - p^4)/625.

| p/q | N | N mod 169 | t seen | t cap at 10M | t cap at 20M |
|---|---:|---:|---|---:|---:|
| 16/1037 | 1850269473 | 13 | 73, 8389 | 9643 | 19286 |
| 12314/57939 | 17993553077302673 | 26 | 1, 151 | 172 | 345 |

For example, `(X,Y,Z,t)=(26502,684083,1738538,151)` gives
`(132510,1859414,3420415,8692690,8748789)` after sorting. Here `pt` is second.

This is reversible for primitive positive solutions up to permutation.
Modulo 5, fourth powers are 0 or 1. Primitivity forces `5` not to divide
`e=qt`, so `pt` is the only summand prime to 5. Conversely, if 5 divided
`t` on the surface, all three roots would be divisible by 5. Thus the gcd
of the five reconstructed entries is `gcd(X,Y,Z,t)` since `gcd(p,q)=1`.
The cap is exactly `floor(20000000/q)`. Both N are 1 mod 16, so primitive
`t` is also odd. **Conditional on catalog completeness**, a further primitive
point up to signs and permutation needs at least `t=19287` or `347`,
respectively. These are lower bounds, not predicted hits.

## Why one plane cannot work

Let `S` be the projective surface above over the rationals. For either N,
`v = ord_13` has `v(N)=1`. Every rational point has all coordinates nonzero:
`t=0` is impossible over the reals, and a sum of two fourth powers, if
nonzero, has valuation divisible by 4 since -1 is not a fourth power mod 13.

**Claim.** Every rational plane containing a rational point of S cuts it in
a geometrically integral quartic of geometric genus 2 or 3.

A singularity of the section over the complex numbers requires the plane
to be tangent to the smooth surface at that point. At `(x:y:z:t)` the
plane coefficients are proportional to `(x^3,y^3,z^3,-Nt^3)`. Normalize
one nonzero coordinate to 1, using t when possible. All coordinate cubes
are now rational. Thus each coordinate is a real cube root times a cube
root of unity. Fourth powers preserve that phase. Writing the phases as
`1,w,w^2`, the three real coefficient sums in the surface equation must
be equal, since `1+w+w^2=0` and w is nonreal.

* **Tangency at infinity.** If `t=0`, each phase must carry positive
  weight, so all three magnitudes are equal. Up to signs the plane is
  `X+Y+Z=0`. It forces
  `2(Y^2+YZ+Z^2)^2=N T^4` at a rational point `(X:Y:Z:T)`, impossible by v.
* **Nonreal tangency with t=1.** The phase 1 group contains `-N`. Both
  other phases must occur, so one spatial coordinate has each phase.
  Up to signs and permutation the point is `(r,sw,sw^2,1)` with positive
  r,s, rational cubes and `r^4=N+s^4`. In fact r,s are rational: for
  `u=s^4`, both `u^3` and `(u+N)^3` are rational. Subtracting gives a
  quadratic over the rationals for u. A real cube root of a rational
  has degree 1 or 3, so u is rational; divide fourth powers by cubes.

In the second case the plane is `r^3 X+s^3(Y+Z)=N T`.
Put `m=N/s^4`. Then `v(m)` is 1 mod 4 and must be
positive: if negative, `v(1+m)=v(m)`, yet `1+m=(r/s)^4`. Substitute
`(X,Y,Z,T)=(rA,sB,sC,T)` in the plane and surface:

    (1+m)A + B+C = mT,      (1+m)A^4 + B^4+C^4 = mT^4.
    D = A-T,                B+C = -(A+mD).
    2(B^2+BC+C^2)^2 = (A+mD)^4 - (1+m)A^4 + m(A-D)^4
      = m(1+m)D^2 [6A^2 + 4(m-1)AD + (m^2-m+1)D^2].

If D is zero then B=C=0 by positivity and hence A=T=0. Otherwise the
bracket has valuation `2 min(v(A),v(D))`: remove the common power of 13
from A,D and reduce to `(D-2A)^2+2A^2`, anisotropic since -2 is a
nonsquare mod 13. The right side has odd valuation, a contradiction.

Thus every geometric singularity is real with t=1. There is at most one
(real cubing is injective), hence it is rational by Galois invariance.
All its coordinates are nonzero. The affine Hessian
`12 diag(x^2,y^2,z^2)` is positive definite on the real tangent plane,
so the quadratic term is nondegenerate: an [ordinary node](https://stacks.math.columbia.edu/tag/0C46).
A repeated component would give infinitely many singularities. A split
into coprime components of degrees d and 4-d would require intersection
number at least 3 by [Bezout](https://web.ma.utexas.edu/users/ikmartin/notes/algebraic-curves-07/),
impossible with at most one transverse crossing. The [plane genus](https://stacks.math.columbia.edu/tag/0BYA)
is 3, reduced by one on normalization if there is a node. This proves the
claim. [Faltings' theorem](https://math.berkeley.edu/~fengt/uniformity.pdf#page=1)
on the normalization, adding back a possible singular point, gives finiteness
per plane. This is not a bound across planes or a restriction on nonplanar curves.

## Replay

Python 3.9+, standard library, from the repository root:

```sh
python3 -B research/research-links/verify.py
python3 -B research/research-links/verify.py --catalog
python3 -B research/research-links/density.py
```

The first checks the published witnesses, polynomial identities by
interpolation and finite residue tests, not the general geometric argument.
The second verifies the digest and rows of the [20M catalog](../../data/primitive-20m.csv)
and scans for both fixed ratios. The third reproduces the density comparison.

## Two other comparisons

* [Power Sums density](https://powersums.jorisperrenet.com/research/4-1-4/):
  92,026 positive primitive rows include one repeat, at 325193.
  Strict counts at 1M, 10M and 20M are 4,496, 45,865 and 92,025.
  The [density calculation](density.py) specializes the [Elsenhans-Jahnel
  benchmark](https://wwwuser.gwdguser.de/~jjahnel/Arbeiten/manin7a.pdf)
  without fitting any rows. Through primes up to one million it gives
  `C = 0.0046077762`, or 92,155.52 at 20M versus 92,025.5 observed
  (the repeated root halves the permutation count for that row).
  This is a truncated product, not an asymptotic proof.
* For [Veselovac's weighted quartics](https://math.stackexchange.com/a/5152271),
  the sole 3:4 summand pair in this catalog gives
  `337*3288960^4 + 7836492^4 + 15189415^4 = 17622169^4`.
  The minimum absolute residual of `337a+p^3(b+c)-q^3d` over signs and
  both orders of 3,4 is 110,520,035: a surface point, **not** a seed on that plane.
