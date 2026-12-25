# Infinitely many primitive tops with four splittable children

Use four different catalog targets $p_i$ as **divisors**, one per child
of a new primitive top. The following recurrence and index progression
specify exact integers by clearing denominators and dividing out the gcd.
[full_split.py](full_split.py) verifies the certificate by modular cycles
of at most 74,362 steps, without expanding those integers or assuming
catalog completeness.

## Rational recurrence

Use the [9/7 quartic](../cube-families/README.md), first placement,
with signed seed $(a,b,c,d,e)=(-9429145,9511740,-5884542,6325290,11723519)$.
Here are all constants and the unshifted chart:

~~~text
k = 9/7,  s0 = k+(b+c)/a,  q0 = (b-c)/a,  D0 = (3(s0-k)^2+q0^2)/(2s0)
h = (b+c+d)/(a s0),  u = h-1,  v = k^3 h
A = 2(1-u^4+v^4),  B = 8(-k-k u^3+v^3)
t0 = (2A s0+B)/(2D0),  w0 = q0(t0^2-A)
R = D0-t s0,  L = t^2-A,  S = B-2tR-s0 L,  Y = tS+RL,  M = S-kL
F(t) = 2SY-3M^2
V(t,w) = (2L, M+w, M-w, 2(kL+uS), 2(L+vS))
~~~

$Y$ is quadratic by cancellation. On $w^2=F(t)$, the fourth powers of
the first four entries of $V$ sum to the fifth entry's fourth power.
Indeed the middle two contribute $2(M^4+6M^2F+F^2)$; the checker proves
the resulting polynomial identity of degree at most eight at nine points.
$V(t_0,w_0)$ is proportional to the seed.

From $P_n=(t,w)$ write $F(t+r)=\sum_{j=0}^4 f_j r^j$. Put

$$
m=f_1/(2w),\quad b'=(f_2-m^2)/(2w),\quad
r=(f_3-2mb')/((b')^2-f_4),\quad P_{n+1}=(t+r,w+mr+b'r^2).
$$

Subtracting $F(t+r)$ from the squared parabola leaves $r^3$ times
a linear polynomial; the displayed $r$ is its root.

## Four simultaneous hits

| Coordinate | $p_i$ | Return to $P_0$ | Hit index | Inner roots for $p_i$ |
|---|---:|---:|---:|---|
| 1 | 17519 | 3492 | 1368 | 1220,8495,13060,15644 |
| 2 | 149111 | 74362 | 31600 | 41140,95885,110150,126952 |
| 3 | 106727 | 7656 | 4908 | 15950,29240,32561,106330 |
| 4 | 81157 | 2932 | 2164 | 10010,30532,49850,77635 |

The checker verifies each prime, primitive inner identity, return, and
that **only** coordinate $i$ of $V$ vanishes modulo $p_i$ at the hit.
The chart constants, coefficients of $F$ and coordinates of $P_0$ all
have denominators prime to $p_i$. At each step the checker inverts
$2w$ and $(b')^2-f_4$ modulo $p_i$, including every step after the hit
up to the return. Thus by induction the rational recurrence exists
indefinitely and reduces to these cycles. The simultaneous indices include

$$
n=5028081993684+60718349062008j,\qquad j=0,1,2,\ldots
$$

since the start has the four hit residues and the stride is the lcm.
At each such index every entry is nonzero modulo at least three of the
four primes, so none can vanish over the rationals. Clearing denominators
and removing the gcd multiplies $V$ by a unit at each prime: the
denominators are units and at least one entry is a unit there. Thus the
absolute children $x_i$ admit the indicated splits scaled by $x_i/p_i$.
The 16 leaves have gcd one by descent of common divisors to the top.
For distinctness, modulo each $p_i$ the checker compares the 12 squared
values $(V_j y/p_j)^2$ for all other branches $j$ and their inner roots
$y$. They are pairwise distinct; every pair is tested somewhere.
The tops exceed 20M independently of the census: for signed primitive
coordinates the target/first-child ratio is 214627335774945 modulo
1291546270099429 (product of the last three primes). For every nonzero
multiple of 17519 of absolute value at most 20M, the resulting target
residue has least absolute value above 20M.

## Why infinitely many

On the smooth projective double cover use $P_0$ as origin and put
$T=(t_0,-w_0)$. At 17 and 29 the quartic coefficients are integral,
and the leading coefficient and discriminant are units, giving good reduction
as in the [seed proof](../cube-families/README.md#good-reductions).
The checker counts 16 and 21 points, respectively, including infinity.
By [injectivity on prime-to-characteristic torsion](https://public.websites.umich.edu/asnowden/teaching/2013/679/L08.html),
a rational prime order other than 17 or 29 would divide both counts,
which are coprime. Order 17 cannot divide 21, nor order 29 divide 16.
Thus $T\ne P_0$ has infinite order.

The parabola function $w-(w_n+mr+b'r^2)$ has pole divisor twice the
fiber at infinity: the checker verifies $f_4<0$, so $(b')^2\ne f_4$
and neither leading term cancels. Each fiber of $t$ is linearly
equivalent to $P_0+T$. Its zero divisor is $3P_n+P_{n+1}$, so in the
group $P_{n+1}=2T-3P_n$ and $P_n=[(1-(-3)^n)/2]T$. These points are
distinct because the integer multipliers are distinct and $T$ has
infinite order. The target/first-child ratio $1+vS/L$ is nonconstant
($vD_0\ne0$, and $S$ has linear coefficient $-2D_0$), hence has finite
fibers. Taking absolute values and sorting can identify only finitely
many signed placements per top. Consequently the progression gives
infinitely many distinct primitive positive tops and hence unbounded
targets, each with a full split.
