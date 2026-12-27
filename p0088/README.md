# P-0088: can a record height be skipped?

[Left to Solve P-0088](https://lefttosolve.com/p/do-balance-gap-records-for-four-p-th-powers-always-increase-p-0088) asks whether successive strict
balance-gap records always rise by one for four nonnegative $p$-th powers,
for every integer $p\ge4$. **This page concerns $p=4$ only.** Acceptance
into the problem catalog is not a solution.

[Current problem, evidence and cubic counterexample](https://github.com/nmicic/four-square-balance/tree/main/problems/four-like-powers-balance-record-jumps)
· [Original note (v1.0.0, Zenodo)](https://doi.org/10.5281/zenodo.25310434)
· [Interactive introduction](https://nmicic.github.io/four-square-balance/problems/four-like-powers-balance-record-jumps/viz/index.html)

## Result through root 20,000,000

The computation supports **no skipped quartic height from 1 through
5,857,864**. This depends on the coverage of the positive and three-root
tables and on the correctness of the smaller-root searches. It is not
a proof for arbitrary heights or exponents.

| What happens in the eligible band | Heights | What we learn |
|---|---:|---|
| The first eligible pure fourth power works | 5,619,795 | Exact first location |
| The first is blocked but a later pure power works | 237,923 | Delayed, not skipped |
| Every eligible pure power is blocked | 146 | A nonzero offset works in every band |

These are disjoint categories. A later pure witness need not be the
first input attaining the height. The last band starts at 19,999,999
and ends at 20,000,002; root 20,000,000 already suffices. No assumption
about the next two roots is needed.

## Why one witness suffices

For a positive integer $n$ representable by four nonnegative fourth
powers, let $M(n)$ be the smallest possible largest root and let $L(n)$
be the least integer $m\ge0$ with $4m^4\ge n$. The gap is $g(n)=M(n)-L(n)$.
A record must beat all earlier representable positive integers. The
first record is height zero at 1.

For $M(n)=d$, the inequality $n\ge d^4$ gives

$$
g(n)\le B(d)=d-\lceil d/\sqrt{2}\rceil
            =\lfloor(1-1/\sqrt{2})d\rfloor.
$$

For $h>0$, the first root with $B(d)=h$ is
$D(h)=2h+\lfloor\sqrt{2h^2}\rfloor+1$.
The **eligible band** runs from $D(h)$ to $D(h+1)-1$. Nothing below
$D(h)^4$ can reach $h$, and nothing below $D(h+1)^4$ can exceed it.
Thus any input in this window with gap $h$ prevents a skip. A delay
means the first possible input failed. A skip would require that a
larger height arrived first.

## Counting pure blockers

A root $d$ is blocked if $d^4$ can be written using only roots below
$d$. Otherwise $(0,0,0,d)$ is optimal and has gap $B(d)$. To mark the
blocked roots, take **all** multiples of:

1. Every target in the [primitive positive catalog](../data/primitive-20m.csv).
2. The six primitive targets with one zero below the cutoff:
   422481, 2813001, 8707481, 12197457, 16003017 and 16430513.
   The [checker](check.py) includes the three summands in each case.
   See [D. J. Bernstein, section 9](https://doi.org/10.1090/S0025-5718-00-01219-9).

Dividing out a common factor gives a primitive identity. Two positive
fourth powers cannot sum to a fourth power by Fermat's exponent-four
result; one smaller summand cannot suffice. Scales divisible by 2 or 5
must **not** be dropped. See [search coverage](../SEARCH.md) for what
was independently checked.

The [146 fully blocked bands](blocked-20m.csv) consist of 142 triples
and four quadruples. The last column gives one primitive divisor per
root, in order. The blocking identities can be checked without assuming
the lists are complete; the claim that these are *all* the bands cannot.

## Worked examples

**Height 98,945.** The three roots 337820, 337821 and 337822 are multiples
of 16891, 353 and 168911 respectively. All three pure targets fail.
Both supplied solvers exclude a representation of $337820^4+1$ using
roots below 337820. The tuple $(0,0,1,337820)$ reaches the height.
Here the witness is also the first location: the pure target and its
successor are consecutive integers.

**Height 5,540,308.** The four roots 18915795 through 18915798 are
respectively $5\cdot3783159$, $4\cdot4728949$, $31\cdot610187$ and
$34\cdot556347$. Each is blocked. One successful witness is
$18915795^4+150^4+650^4$, with zero as the fourth root. This is not a
claim that the offset is minimal.

**The two witness files.** [General offsets](offsets-20m.csv) allow up to
three positive auxiliary roots. [Two-root offsets](two-roots-20m.csv)
use exactly two different positive auxiliary roots and one zero. Each
file covers the same 146 bands. Write $s$ for `scale`, $k$ for `core`
and $\delta$ for `delta`. A row means

$$
d=sk,\qquad n=d^4+u_1^4+u_2^4+u_3^4=s^4(k^4+\delta).
$$

The checker verifies $4(d-h-1)^4<n\le4(d-h)^4$ and $n<(d+1)^4$.
To show $M(n)=d$ one must also exclude **every** representation with
roots below $d$, allowing zeros and repeats. The scale consists only of
2s and 5s. Divisibility by 16 or 5 forces every root divisible by 2 or
5 respectively, by fourth-power residues. Hence it is equivalent to test
$k^4+\delta$ with all roots below $k$.

The negative results come from CPU searches on the reduced targets
in December 2026, not the GPU enumeration of pure powers. The general
offset table grew from 72 bands at 12M to 114 at 16M, 131 at 18M and
146 at 20M. On December 22 both searches retained the earlier 131 rows
and added 15 more. The archived search and replay records for all 30
new witnesses match the published rows. The Linux executables for that
last batch had these SHA-256 hashes:

| Program | SHA-256 |
|---|---|
| [Offset search](offset.cpp) | `a558fa8a27409f33d83c410fce8b93400febf19aec6cff69498f8d6d452e4914` |
| [Separate certifier](certify.cpp) | `d18dec9e2ecd2e1b942605f1e06efc3f6f6049fdf2103bca3914a18696e23c6b` |

This release includes the witness tables and [replay instructions](#reproduce),
not those binaries or raw receipts. Checking a CSV alone cannot establish
that a smaller-root representation is absent.

The [pair ranker](ranking.py) tries 300 reduced pairs per band. In
145 bands the stored pair ranks first. At height 1,787,945 the first
choice was blocked; the second worked. The reduced root 130 appears
in 126 first choices. Dropping only the modulo-169 score reduces this
to four. That is a ranking effect, not a necessary root.

## Exact delays through root 500,000

For heights 1 through 146,446, [the delay table](delays-500000.csv)
records all 3,615 blocked first roots and the winning offset at each.
For other heights in this prefix the first location is $D(h)^4$.
These results overlap the census above; they do not extend its range.

| Winning offset | 1 | 2 | 3 | 16 | 18 |
|---|---:|---:|---:|---:|---:|
| Heights | 3,261 | 267 | 82 | 4 | 1 |

Below $(d+1)^4$, attaining height $h$ at $d=D(h)$ requires a root $d$.
Consequently only sums of three fourth powers can be candidate offsets.
The table gives every optimal triple and one smaller-root identity at
each earlier candidate. At $d=432684$, offsets 0, 1, 2, 3, 16 and 17
are blocked. Offset 18 works with $(1,1,2)$. In particular, three
distinct auxiliary roots first become possible at 17, but do not win
here. The [first-offset solver](first.cpp) enumerates through offset
4096 and fails on exhaustion instead of reporting a skip.

## Reproduce

From the repository root:

~~~sh
python3 -B verify.py
python3 -B -m p0088.ranking
python3 -B -m p0088.consecutive
make p0088
python3 -B verify.py --replay 98945
~~~

The first three commands need only Python 3.9+. They verify the files,
band census, arithmetic, earlier blockers, ranking and
[consecutive obstruction constructions](CONSECUTIVE.md).
The [95 single-offset identities](one-slot.csv) come from the
[Equal Sums of Like Powers archive](https://powersums.jorisperrenet.com/4th-powers/4-1-3/);
see [credits by row](CONSECUTIVE.md#identity-credits).
The Python checks do **not** establish negative cap verdicts. The last command reruns
the [sieve](offset.cpp) and [separate certifier](certify.cpp) for both
stored witnesses at the selected height. See [build instructions](../SEARCH.md).

The following are optional, expensive computations:

~~~sh
python3 -B verify.py --replay all --jobs 4
OMP_NUM_THREADS=4 python3 -B verify.py --delays
OMP_NUM_THREADS=4 ./build/replay18
~~~

The first checks every distinct reduced witness target with both
solvers. The second repeats the 3,615 delayed first-root searches.
The third is a separate pair search for the specific offset-18 result.
It allocates a 16 GiB table plus working storage.
A successful finite search says nothing about whether
two auxiliary roots always suffice beyond this cutoff.
