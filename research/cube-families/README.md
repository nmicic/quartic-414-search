# A quartic family at k = 9/7

The [standalone project](https://github.com/nmicic/quartic-family-9-7)
and [archived proof](https://doi.org/10.5281/zenodo.25508006) give the seed
and three examples derived from it using the construction of
[Matej Veselovac and Tito Piezas III, Sections 3 and 4](https://arxiv.org/abs/2610.12181v1).
Here we check the seed against the 20M catalog and show how the four
targets give a [blocked interval](#separate-observation-for-p-0088).
This concerns equal sums of fourth powers, **not** a resolution of P-0088.

## Result

There are infinitely many primitive nonzero signed integer tuples with
e positive satisfying

    a^4 + b^4 + c^4 + d^4 = e^4,
    343(e-a) = 729(b+c+d).

A seed in the order used below is

    (a,b,c,d,e) = (-9429145, 9511740, -5884542, 6325290, 11723519).

Both sides of the first identity equal 18890000372501014822219576321.
Both sides of the second equal 7255363752. The signed equation is
unchanged by any permutation of b,c,d. The catalog stores the absolute
values in increasing order. Restore the signs and the distinguished
coordinate a before testing the linear identity.

Run from the repository root with Python 3.9+ (standard library only):

~~~sh
python3 -B research/cube-families/verify_9_7.py
~~~

The [standalone checker](verify_9_7.py) uses only the displayed seed.
It reconstructs the quartics, checks their nonsingularity
and point counts, and prints three further primitive tuples. They are
computed from the seed, not additional small catalog hits.

## Proof

Write k=9/7, X=b/a, Y=c/a, Z=d/a, E=e/a. Put p=X+Y, q=X-Y,
s=p+k, h=(p+Z)/s, u=h-1 and v=k^3 h. Fix h at its seed value.
Then Z=k+us and E=1+vs. For s nonzero, completing the square gives

    (3p^2+q^2)^2 = 8(p^4-Z^4-1+E^4),
    D=(3p^2+q^2)/(2s),   D^2 = A s^2+B s+C,
    A=2(1-u^4+v^4),   B=8(-k-ku^3+v^3),   C=12(k^2(1-u^2)+v^2).

Indeed the constant and linear terms in the numerator vanish since
p=s-k and v=k^3(1+u). Conversely the conic equation and
q^2=2sD-3(s-k)^2 imply the desired fourth-power identity.

Use subscript 0 for seed values. Intersect the conic with D=ts+R,
where R=D0-t*s0. By the sum of roots, the second intersection is
(s,D)=(S/L,Y1/L), with

    L=t^2-A,   S=B-2tR-s0*L,   Y1=tS+RL.
    w=qL,      w^2=F(t)=2S*Y1-3(S-kL)^2.

Y1 has degree at most two since the cubic terms cancel. The tangent at
the seed has slope t0=(2A*s0+B)/(2D0). Thus the two points
(t0,+/-w0), w0=q0*L(t0), are rational and distinct; the checker
verifies the nonzero denominators and w0. They exchange X and Y.
They are **not** two different unsigned catalog solutions.

### Good reductions

The checker interpolates F(t0+r) at r=0, +/-1, +/-2, not F(r).
For the first placement the reductions in increasing powers of r are
[1,4,13,0,12] mod 17 and [5,19,23,24,17] mod 29. For coefficients
(A4,A3,A2,A1,A0) in descending order, put (a,b,c,d,e)=(A4,A3,A2,A1,A0)
temporarily. The checker uses the quartic discriminant identity

    I=12ae-3bd+c^2,  J=72ace+9bcd-27ad^2-27b^2e-2c^3,
    27 disc = 4I^3 - J^2.

At each indicated prime the coefficients are integral there, the
leading coefficient is a unit, and the discriminant is nonzero modulo
the prime. The two charts w^2=F(t0+r) and
(w/r^2)^2=(1/r)^4 F(t0+r) at infinity give a smooth proper double
cover of the projective line, branched at four distinct roots. Thus
it has genus one and good reduction. The counts include every point
at infinity (the square roots of the leading coefficient).

| Signed d in the seed | h | Prime: point count | Second prime: point count | Digits in generated e |
| ---: | ---: | ---: | ---: | ---: |
| 6325290 | -19208/16397 | 17: 16 | 29: 21 | 107 |
| 9511740 | -7740824/9086341 | 17: 16 | 41: 35 | 130 |
| -5884542 | 7740824/2888545 | 17: 24 | 23: 23 | 131 |

The first row alone suffices. The last two repeat the proof for cyclic
permutations of b,c,d, not three independent seeds or a rank-three claim.

Take (t0,w0) as origin. For a rational point of prime order l, reduction
at a good prime p different from l preserves that order
([Snowden, Lecture 8, Reduction of torsion points](https://public.websites.umich.edu/asnowden/teaching/2013/679/L08.html)).
For each row, the two counts are coprime and neither reduction prime
divides the count at the other prime. This excludes every prime order,
including the two reduction primes. For instance, in the third row use
17 to exclude order 23. Thus (t0,-w0) has infinite order.

### Back to integers

Recover (1,X,Y,Z,E) from s=S/L, q=w/L, X=(s-k+q)/2 and
Y=(s-k-q)/2. The rational function s is nonconstant:
s-s0=(B+2As0-2tD0)/L with D0 nonzero. Its fibers are finite.
Exclude the finitely many poles, zeros of s and vanishing coordinates
(none is identically zero at the seed). Infinitely many distinct rational
tuples remain. Clear denominators, divide by the common gcd, and choose
the sign giving positive e. Each absolute sorted tuple has only finitely
many signed orderings. This proves infinitude even after that identification.

In fact the signs and strict absolute ordering of the seed can be
preserved. The [real points form a compact topological group](https://www.maths.tcd.ie/pub/Maths/Courseware/EllipticCurves/2016/RealCase.pdf).
Take a convergent subsequence of distinct positive multiples of the
infinite-order point. Consecutive differences in this subsequence
approach the origin and are nonzero, hence give infinitely many distinct
rational points arbitrarily near the seed. The inverse map is continuous
there, and none of the sign or strict order inequalities can change in
a sufficiently small neighborhood. This does not predict the signs of
the particular generated examples.

For each additional example the script matches the constant, linear
and quadratic terms of F(t0+r) by the square of a quadratic starting
at w0. After factoring out r^3, one linear equation gives a new r.
It verifies the resulting tuple directly, independently of infinitude.

## Separate observation for P-0088

The four positive targets (seed, then examples in table order) are
pairwise coprime. This is a finite arithmetic check, not a general
property of the curve. Denote them by e_i, i=0,1,2,3. Write P for
their product, and choose the least nonnegative R satisfying
R = -i mod e_i. The checker verifies that D=R+5P is a 375-digit start
of a complete four-root band for B(d)=floor((1-1/sqrt(2))*d):

    B(D-1) < B(D) = B(D+1) = B(D+2) = B(D+3) < B(D+4).

Multiply each tuple by (D+i)/e_i. Every eligible root now has a split
with four strictly smaller absolute roots, all using the **same signed
relation**. The scaled tuples need not be primitive. With alpha=1-1/sqrt(2),
every D=R+jP for which 0 < frac(alpha*D) < 1-3*alpha has the same
alignment. There are infinitely many such j by irrational rotation
([alignment proof](../../p0088/CONSECUTIVE.md)). This rules out
pure targets in those bands, not offsets. It does not show arbitrarily
long runs or produce a skipped height.

## Catalog checks and limits

[scan.py](scan.py) tries all signs and distinguished positions on each
canonical positive primitive row. For each positive reduced fraction
(e-a)/(b+c+d) it tests the numerator and denominator for exact cubes.
Reversing the other three signs covers negative k by positive k.
The filter emits one witness per row and positive k.

~~~sh
python3 -B research/cube-families/scan.py data/primitive-20m.csv
~~~

There are 21 (row, k) hits in 92,026 rows. The three above 10M are
k = 9/7 at e = 11,723,519, k = 1/5 at 12,674,911 and k = 5/6 at
19,350,907. Only one row in the catalog gives k = 9/7. This makes no
priority claim. The infinitude argument requires only the displayed
seed, not the completeness of the catalog.
