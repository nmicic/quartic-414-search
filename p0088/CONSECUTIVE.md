# How long can pure powers fail?

There are infinitely many starting heights for which **at least 3,529
consecutive heights** have no eligible pure fourth-power witness.
There are also infinitely many starts of **28 consecutive heights**
where adding any single auxiliary fourth power to an eligible root
still fails. Neither statement exhibits a skipped record.

These are constructions far beyond the 20M cutoff, not lengths observed
within that range. They need specific verified identities, not a complete
catalog. Run from the repository root:

~~~sh
python3 -B -m p0088.consecutive
~~~

## From roots to complete height bands

Take $L$ target roots $e_i$, indexed from $i=0$ to $L-1$, with identities
splitting each $e_i^4$ into strictly smaller fourth powers. Solve

$$
D\equiv-i\pmod{e_i}.
$$

For pairwise coprime targets the Chinese remainder theorem gives a
progression $D=r+jP$, where $P$ is the product. For any positive member,
multiply the roots of identity $i$ by $(D+i)/e_i$. This blocks every
pure target from $D^4$ through $(D+L-1)^4$ in root order.

Write $\alpha=1-1/\sqrt{2}$, $B(d)=\lfloor\alpha d\rfloor$ and let $u$
be the fractional part of $\alpha D$. To start at a band boundary we need
$B(D-1)<B(D)$, or $u<\alpha$. To finish at least $K$ complete bands
we need $B(D+L)\ge B(D)+K$. The root $D+L$ need not be blocked.
Set

$$
K=\lfloor\alpha(L+1)\rfloor,\qquad
\max(0,K-\alpha L)<u<\alpha.
$$

This open interval is nonempty because $\alpha(L+1)$ is irrational.
Since $\alpha P$ is irrational, the fractional parts along the progression
are dense in every tail. Infinitely many positive starts therefore qualify.

## Two certificates

1. **Pure powers.** The [checker](consecutive.py) chooses **12,049**
   pairwise coprime targets in the [catalog](../data/primitive-20m.csv).
   It prefers fewer distinct prime factors and then a larger smallest
   prime factor. This is not an optimality claim. Substitution gives
   $K=3529$. The least nonnegative CRT solution is already aligned;
   the checker tests each divisibility and both boundaries with integers.
2. **One extra root.** The [95-row certificate](one-slot.csv) contains
   ordered triples $(e,a,b)$ from the [Equal Sums of Like Powers archive](https://powersums.jorisperrenet.com/4th-powers/4-1-3/).
   See [identity credits](#identity-credits) below.
   The checker recovers the integer $c$ and verifies $e^4=a^4+b^4+c^4$.
   The targets may share factors. To merge a constraint into $r+jP$,
   check $\gcd(P,e_i)\mid(-i-r)$, solve after dividing by this gcd,
   and replace the period by the least common multiple. The row order
   makes all constraints compatible. Here $K=28$ and $D=r+4P$ works.

For the second construction write $d=ke$ and take any integer $0\le t<d$.
Then

$$
d^4+t^4=(ka)^4+(kb)^4+(kc)^4+t^4.
$$

Every root on the right is below $d$, so the gap is at most $B(d)-1$.
This excludes a uniform strategy using just one auxiliary root. It does
not exclude two, which is why the [two-root test](README.md) is relevant.

## A smaller check

Let $D=100283938847086722$. In order, the six roots starting there
are multiples of 651, 4267, 9137, 2501, 5543 and 353. These cover two
complete bands, at heights 29372485644214658 and 29372485644214659.
The same script checks the six identities and band boundaries.

The original alignment example used 222 pairwise coprime targets from
[Wroblewski's table](https://www.math.uni.wroc.pl/~jwr/eslp/414.txt)
for 65 complete bands.

## Can the lengths be unbounded?

Let $S$ contain all roots admitting a pure split into four nonnegative
strictly smaller fourth powers. Arbitrarily long runs of completely
blocked bands exist if and only if, for every positive integer $m$,
some $e\in S$ is coprime to $m$.

Indeed, starting with $m=1$ and replacing it by $me$ at each step
produces as many pairwise coprime targets as needed. Conversely, if
every member of $S$ shares a factor with a fixed $m$, each run of
$m$ consecutive roots contains one congruent to 1 modulo $m$, which
cannot belong to $S$. The finite certificates do not establish this
avoidance property.

## Identity credits

The table gives the [archive's attributions](https://powersums.jorisperrenet.com/4th-powers/4-1-3/)
for [one-slot.csv](one-slot.csv). The indices are the CRT positions
$i=0,\ldots,94$ in file order, excluding the header. Each entry was
matched by target and the two smallest roots, checking the third by
exact fourth powers.

| Archive credit | Positions |
|---|---|
| Allan MacLeod | 46 |
| Anders Berg | 2, 13, 62 |
| Andrew Bremner | 1, 67, 82 |
| D.J. Bernstein | 42, 69 |
| Dan Fulea | 37 |
| Hisayasu Nakao | 15, 73, 83, 94 |
| Juergen Rathmann | 5 |
| Matej Veselovac | 11, 12, 18, 19, 21, 22, 26, 38, 41, 45, 55, 57, 59, 74, 75, 77, 86, 87, 93 |
| Robert Gerbicz | 32, 48 |
| Robert Gerbicz, Leonid Durman, Yuri Radaev, Alexey Zubkov | 30, 66 |
| Roger Frye | 16, 23, 27, 28, 29, 34, 35, 39, 40, 43, 52, 53, 56, 76, 85, 89, 91, 92 |
| Seiji Tomita | 3, 4, 7, 9, 10, 14, 17, 20, 24, 31, 33, 36, 44, 49, 50, 51, 60, 61, 63, 65, 68, 70, 72, 78, 79, 80, 81, 84, 88, 90 |
| Tito Piezas III | 0, 6, 8, 25, 47, 54, 58, 64, 71 |
