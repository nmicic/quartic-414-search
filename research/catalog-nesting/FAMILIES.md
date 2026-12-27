# Distinct fourth powers from one primitive top

[Explore the symbolic trees](https://nmicic.github.io/quartic-414-search/research/catalog-nesting/viz/index.html#families) · [Bounded catalog](README.md) · [Original 16-leaf proof](PROOF.md)

How many ways can we write the **same** fourth power as a sum of distinct
positive fourth powers by deciding where to stop splitting its summands?

* One ordered tree has 117 distinct node values. Its 88 leaves give
  **5,679,496 different decompositions** when we allow early stops but
  keep the top split. For example, 806,676 of them have exactly 52 terms.
* Infinitely many primitive positive tops admit that tree. For each
  fixed nonnegative integer $m$ we can also extend one path to get
  $88+3m$ distinct leaves, retaining the four splittable children.
* A second placement of the seed gives **every possible nontrivial
  leaf count**, $4+3m$, on infinitely many primitive positive tops for
  each fixed $m$. Only one child needs to split repeatedly in this case.

Here a split replaces $x^4$ by $a^4+b^4+c^4+d^4=x^4$ with four positive
integer roots. It adds three leaves. A primitive top has first-level
children of gcd one. The inner equations can be scaled. A prime dividing
all the leaves would divide their parents, and hence all four first-level
children. Thus every stopping choice considered here also has gcd one.

These are constructions, not records of the 20M census. The tops are
specified by recurrences, not expanded as decimal integers. The target
can depend on $m$; no fixed positive integer supports arbitrarily long
paths of strictly decreasing positive roots. The trees need not have
uniform depth. No completeness assumption on the catalog is needed.

## A tree with 88 leaves

Use the signed $k=9/7$ seed with
$(a,b,c,d,e)=(-9429145,9511740,-5884542,6325290,11723519)$.
The original [rational chart and recurrence](PROOF.md#rational-recurrence)
define points $P_n=(t_n,w_n)$ and signed coordinates
$V=(2L,M+w,M-w,2(kL+uS),2(L+vS))$. Normalize by clearing denominators,
removing the common gcd and taking absolute values. Write $x_1,\ldots,x_4$
for the resulting children in that order. The target of a constructed
tree is the normalized fifth coordinate, **not** the seed or the index $n$.

A hit at $H$ modulo a prime $p$ means that just the indicated child
vanishes, with the point returning to the seed after $T$ steps.
Each row also gives an exact identity $p^4=\sum y_i^4$. Apply rows
**in the order shown within each branch**, splitting every current leaf
of that branch by the next row.

| Branch | Prime | Inner roots | T | H |
|---:|---:|:---|---:|---:|
| 1 | 17519 | 1220, 8495, 13060, 15644 | 3492 | 1368 |
| 2 | 149111 | 41140, 95885, 110150, 126952 | 74362 | 31600 |
| 3 | 106727 | 15950, 29240, 32561, 106330 | 7656 | 4908 |
| 4 | 81157 | 10010, 30532, 49850, 77635 | 2932 | 2164 |
| 1 | 263761 | 18805, 50498, 210040, 231800 | 32892 | 15084 |
| 4 | 51659 | 20555, 30660, 40080, 43188 | 25732 | 2908 |
| 4 | 162713 | 27620, 94435, 115016, 145310 | 81003 | 60483 |

All seven conditions hold on the progression

$$
n=19724687572068816279342732+28908289169876436693196824j,\qquad j\ge0.
$$

The start reduces to each $H$ modulo $T$ and the stride is a multiple of
each $T$. The first four conditions are the ones in the published
16-leaf construction. This is a subprogression of that construction,
so the rational orbit exists, all entries are nonzero and the target
exceeds 20M. At each prime the chart denominators are units, as are all
the divisors used throughout the modular cycle. At least one coordinate
is a unit there. Thus normalization multiplies the whole vector by a
unit at that prime. It follows that $x_i$ is divisible by the product of
the distinct primes assigned to branch $i$.

For example, the first two levels under $x_1$ include
$x_1(1220/17519)$ and $x_1(1220/17519)(18805/263761)$. Every factor
replaces a fourth power by an equal sum of four integer fourth powers.
The four branches yield $16+4+4+64=88$ leaves.

### Distinct intermediate values

Every node below the top has the form $x_i A/B$, using a prefix of
the assigned rows. Include the top as branch 5 with $A=B=1$. For any
two nodes, choose a prime from the table assigned to neither branch.
Compare the following residues at that prime's hit:

$$
(V_i A B')^2 \quad\text{and}\quad (V_{i'} A' B)^2 \pmod p.
$$

A difference rules out equality over the integers: denominators are
units, the common normalization is a unit, and squaring removes the
signs. Failure to separate at one prime is not evidence of equality;
try the next. The widths by depth are 1, 4, 16, 32, 64. Checking in
table order separates 4,560 pairs at 17,519, another 2,121 at 149,111
and the last 105 at 106,727. This covers **all 6,786 pairs**, including
the 3,828 pairs of leaves. Reordering the prime factors preserves the
fully expanded products but requires a new check for intermediate nodes.
The original four-row tree separately passes all 210 node pairs, including
120 leaf pairs.

### Counting the ways to stop

At a terminal node there is one choice. Else we may stop, or make
independent choices at each of its four children. For complete branches
of depth $d$, put $C_0=1$, $C_{d+1}=1+C_d^4$. The top is required to
split. The branches have depths 2, 1, 1 and 3, so we get

$$
C_2 C_1 C_1 C_3 = 17\cdot2\cdot2\cdot83522=5679496.
$$

Two different stopping choices differ at some node. As all node values
are distinct, the sets of fourth powers differ even without regard to
order. We do not count different orders of making the same splits.

For the distribution put $B_0(z)=1$, $B_{d+1}(z)=1+zB_d(z)^4$.
The coefficient of $z^s$ in $zB_2(z)B_1(z)^2B_3(z)$ counts
decompositions with $1+3s$ leaves. The same rule with a product of four
possibly different polynomials works for the nonuniform extensions.

| Leaves | Ways | Leaves | Ways | Leaves | Ways |
|---:|---:|---:|---:|---:|---:|
| 4 | 1 | 34 | 81385 | 64 | 323850 |
| 7 | 4 | 37 | 153924 | 67 | 171309 |
| 10 | 14 | 40 | 263863 | 70 | 74703 |
| 13 | 56 | 43 | 409364 | 73 | 26339 |
| 16 | 205 | 46 | 572880 | 76 | 7315 |
| 19 | 710 | 49 | 719850 | 79 | 1540 |
| 22 | 2282 | 52 | 806676 | 82 | 231 |
| 25 | 6558 | 55 | 798392 | 85 | 22 |
| 28 | 16846 | 58 | 689496 | 88 | 1 |
| 31 | 38960 | 61 | 512720 | | |

## Why the constructions continue

Here is the common argument behind the two extensions. Use the
[parabola recurrence](PROOF.md#why-infinitely-many) on the smooth
projective quartic with origin $P_0$ and $U=(t_0,-w_0)$. Its divisor
calculation gives $P_{n+1}=2U-3P_n$ and
$P_n=[(1-(-3)^n)/2]U$. For the second placement the same calculation
applies because the square of the parabola's leading coefficient minus
the leading quartic coefficient is a unit along the checked cycle.
In particular, no leading term cancels at infinity.

Let $C$ be the designated signed coordinate, $p$ its prime, $H$ its
hit and $T$ a return time. The finite checks below verify good reduction
and show that all recurrence divisors are units on the full cycle.
Since $2w$ is a unit, $t$ is a local coordinate on the hit disk, the
points reducing to $P_H$. Here $v_p$ denotes the exponent of $p$.

The $T$-step map is affine with multiplier $\lambda=(-3)^T$ on point
differences. On the hit disk it acts on the first digit $C/p\bmod p$
as $x\mapsto\lambda x+b\bmod p$: translation identifies the tangent
spaces at the same reduced point, and the first-order Taylor expansion
gives the affine action. Indeed the first two digits in each row below
differ, so $t$ changes by valuation exactly one and the derivative of
$C$ in that coordinate is a unit. The coordinate $C$ therefore preserves
difference valuations on the disk.

| p | H | T | First three digits at H, H+T, H+2T | Affine map mod p | Steps to zero | Return multiple R |
|---:|---:|---:|:---|:---|---:|---:|
| 51659 | 2908 | 25732 | 51490, 18585, 41563 | 20710x + 5763 | 7436 | 25829 |
| 353 | 25 | 166 | 169, 342, 279 | 18x + 124 | 57 | 176 |

In both cases $\lambda\not\equiv1$ but $\lambda^R\equiv1\bmod p$,
so the affine map raised to $R$ fixes every digit. The following
progressions $N+Dj$ preserve the zero digit, hence $p^2\mid C$ in the
local ring. In the first row the start uses $j=16082$ in the seven-prime
progression and the stride is that progression's stride times 25829.

| p | N | D | $(-3)^D\bmod p^2$ |
|---:|---:|---:|---:|
| 51659 | 464922831117524923716270666300 | 746672200968738483348580767096 | 1566042586 |
| 353 | 9487 | 29216 | 10944 |

### Lifting the zero digit

Write $Q=P_T$, in the kernel of reduction. The formal logarithm on this
kernel preserves valuations over $\mathbb Q_p$ for the odd primes here
([Silverman, *The Arithmetic of Elliptic Curves*, IV.6.4](https://www.math.ens.psl.eu/~obenoist/refs/Silverman.pdf#page=150)).
Translating by a disk point identifies the local parameter with a formal
parameter by an integral change of variable with unit linear term.
Since $P_{H+T}-P_H=[(-3)^H]Q$, the nonzero first change of digit gives
$v_p(\log Q)=1$. This also proves $U$ is not torsion.

Put $\kappa=(-3)^D$. Both tabulated residues satisfy
$v_p(\kappa-1)=1$. As $T\mid D$ and $\lambda-1$ is a unit,
$P_D=[(\kappa-1)/(\lambda-1)]Q$ has logarithm of valuation 2.
For $j>i\ge0$ the difference $P_{N+Dj}-P_{N+Di}$ equals

$$
\left[(-3)^{N+Di}\frac{\kappa^{j-i}-1}{\kappa-1}\right]P_D.
$$

The quotient has valuation $v_p(j-i)$ by binomial lifting. Hence
$v_p(C(P_{N+Dj})-C(P_{N+Di}))=2+v_p(j-i)$. For any $r\ge2$,
the $p^{r-2}$ consecutive indices starting at $j=0$ therefore cover
every multiple of $p^2$ modulo $p^r$ exactly once. The zero residue
gives an entire infinite index class modulo $p^{r-2}$. The displayed
base progressions alone are not sufficient for $r>2$.

The integer multipliers of the non-torsion point $U$ are distinct.
The target/first-child ratio $1+vS/L$ is nonconstant because $vD_0\ne0$
and $S$ has nonzero linear coefficient $-2D_0$ whereas $L$ does not.
It has finite fibers. Only finitely many signed placements are possible
for each positive target, so each infinite class gives infinitely many
distinct primitive targets. Zeros of a nonzero coordinate function can
be discarded: there are finitely many, and each coordinate is nonzero
at the seed. Normalization preserves the divisibility since the other
coordinates are units at the indicated prime.

## The two extensions

**Keep the 88-leaf tree.** For $p=51659$ take $C=2(kL+uS)$ and
$r=m+2$. If $v_p(x_4)=s$, the fourth branch has nodes of valuations
$s$ or $s-1$ because its ordered rows use this prime just once and
every inner root is a unit. The other branches and top are units.
Split one terminal node of the fourth branch using the 51659 row and
repeat along one path for $m$ steps. The new levels have valuations
$s-2,\ldots,s-1-m$, all positive. Each new level has four distinct
siblings. No new node can equal an old node or a node on another level.
This proves distinctness for all stopping choices, with $88+3m$ leaves
when fully expanded.

**Use 353 alone.** Take the reordered signed seed
$(-9429145,6325290,-5884542,9511740,11723519)$ and $C=M-w$.
The hit at 25 gives $(223,263,0,97,101)\bmod353$; the four nonzero
squares are distinct. At 9487 and 38703 the digits $C/353^2\bmod353$
are 115 and 175. For example, $j=204$ gives the next zero digit at
$n=5969551$ (the first difference is 60 modulo 353). At $n=9487$ the
valuation is exactly two, already enough for seven distinct leaves.

For $m$ further splits take $r=\max(2,m+1)$. Start at child 3 and
repeat along one path using

$$
353^4=30^4+120^4+272^4+315^4.
$$

Each new level loses exactly one factor of 353 and retains at least
one. Siblings differ, the other branches and top are distinct units,
and the same separation by valuation applies. Thus every $4+3m$ is
realized without requiring all four branches to split.

## Replaying the finite evidence

From this directory, run **node viz/test-families.cjs**. The browser
also offers a replay for the selected construction under **Certificate**.
The finite checks establish the cycles, hits, split identities, pair
comparisons and lifting checkpoints. The arguments above, not a finite
replay, supply infinitude and arbitrary exponents. The original exact
chart check is in [full_split.py](full_split.py); the new tests use the
same rational identity for both placements.

The [9/7 seed](https://doi.org/10.5281/zenodo.25508006) uses the
Veselovac–Piezas construction. The eight finite split rows come from
the [20M catalog](../../data/primitive-20m.csv).
