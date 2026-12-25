# Structure of the positive (4,1,4) catalog

A top is the root `e` in `a^4+b^4+c^4+d^4=e^4`. Count unordered positive
representations, allowing repeats unless specified. L = 1..10M, H = 10M+1..20M.
Run from the repo root with Python 3.9+ (standard library):

```sh
python3 -B research/catalog-structure/analyze.py | diff -u research/catalog-structure/results.txt -
```

[Script](analyze.py) reads the [20M catalog](../../data/primitive-20m.csv).
It checks its digest and uses [catalog.parse](../../src/common/catalog.py) for range, positivity,
ordering, gcd, exact fourth powers and uniqueness. [Output](results.txt)
includes the witnesses. They stand alone; counts and minima beyond the files
assume complete primitive coverage through 20M. No zero terms or priority claims.

## What H changes

| Top range and scope | Exactly 2 ways | 3 | 4 | 5 | 6 |
|---|---:|---:|---:|---:|---:|
| L primitive | 300 | 1 | 0 | 0 | 0 |
| H primitive | 299 | 1 | 0 | 0 | 0 |
| L all | 15,331 | 644 | 37 | 5 | 0 |
| H all | 21,069 | 1,325 | 99 | 10 | 1 |

* The primitive triples of representations are at **5,971,231** and
  **12,086,361**. Each uses 12 different summands. Neither has a fourth way
  even after scaling. The only internal repeat is 244,580 at top 325,193.
* **12,059,817** is the only five-way top in H using an H row. Four ways
  come from L divisors. The sole six-way top **18,590,607** uses only L:
  lift all five ways at 6,196,869 by 3 and the row at 978,453 by 19.
* **37,368,261** has **eight nonprimitive ways**, using 32 distinct summands.
  Seven come from L; the eighth is the H row at 12,456,087 times 3.
  Through 40M this is the only top with at least seven nonprimitive ways:
  the count jumps from six to eight. This alone gives *at least* eight ways
  overall, not a minimum.

Indeed every representation has a unique primitive source by dividing by
its gcd. With `P(d)` primitive rows at top d, sum `P(d)` over divisors of
the target for all ways, or **proper** divisors for nonprimitive ways.
The latter are at most half the target, so that census reaches 40M without
knowing anything about primitive rows above 20M.

## Eight ways

Is 37,368,261 the first top with at least seven ways? If so, it is also
the first with at least eight. The eight scaled identities establish
the upper bound; the minimum is **conjectural**.

Write S(e) for the number of scaled ways and P(e) for the primitive ones.
If 2 or 5 divides e it divides all four roots (fourth powers are 0 or 1
modulo 16 and modulo 5). Dividing through preserves the count, so a
first top must be coprime to 10. Its proper divisors are at most e/3.
Thus the 20M catalog determines S for these tops through 60M, assuming
complete coverage. Only 37,368,261 reaches seven by scaling alone.

We separately searched every such top with S >= 2 strictly between
20,000,000 and 37,368,261, on a 1,400-band grid. The four control tops
per run are excluded from the counts below.

| Selection | Targets | Primitive rows found | Largest S + P |
|---|---:|---:|---:|
| S >= 4 | 175 | 3 | 6 |
| S = 3 | 1,467 | 48 | 4 |
| S = 2 | 16,114 | 299 | 4 |

The [350 primitive rows](sparse-rows.csv) are **not a contiguous
extension** of the catalog. Of the remaining eligible tops in this
interval, 257,350 have S = 1 and 6,672,198 have S = 0. To reach seven
they would need at least six or seven primitive rows, respectively.
The observed maximum of three through 20M is not a bound above it.

From the repository root, `python3 -B research/catalog-structure/sparse.py`
reconstructs the selections, checks their original hashes and verifies
the identities and counts. It cannot detect an omitted search result.
Add `--tops 4`, `--tops 3` or `--tops 2` to print the corresponding input
list, including controls 5,640,243, 12,059,817, 18,590,607 and 37,368,261.
For a replay use the [CUDA build](../../SEARCH.md#full-gpu-campaigns)
with `Q414_DEVICE_INDEX=1` and `Q414_LOAD=10`. For each band index
0 through 1,399, pass `37368261 1400 INDEX` followed by each selected
top twice as a single-point interval to `build/gpu/spill`. Merge the
primitive rows from all bands, remove the controls and sort by
`(e,a,b,c,d)`. Raw per-band logs are not included.

## Shared roots and reusable equalities

Of 28,275 unordered pairs of different raw rows sharing a coordinate, just
two share two (both LL). The output counts each shared coordinate once per
pair: 28,277 incidences. Tops 265,503 and 335,747 share 208,454 and 229,610;
two rows at 6,753,199 share 3,181,532 and the top itself. Even allowing
scaling, the only common tops through 20M with overlapping summands between
ways are **6,753,199**, **8,748,789** and their doubles.

Index all pairs among the five coordinates by reduced ratio. Exactly 13
ratios occur twice. Scale each pair of rows by the least matching factors,
subtract and cancel: ten share two summands (SS), three a summand and
top (ST). All leave **3+3**, never 2+2. Divide out the *remaining* gcd
and sort both sides. The 13 results are distinct; ten LL, three LH, no HH.
In [results.txt](results.txt), equality of triples means equality of sums
of fourth powers. Two examples:

* Smallest maximum root among these 13: match 47,447 times 7 with 99,501
  times 10 and divide by 17 after cancellation.
  `1141^4 + 18410^4 + 58530^4 = 13500^4 + 19537^4 + 58450^4`.
* Smallest maximum among the LH results: 54,423 times 2,432 meets
  16,709,193 at 8,268,800 and 16,452,480.
  `1303568^4 + 1357385^4 + 132356736^4 = 16709193^4 + 106516736^4 + 115520000^4`.
  All three LH outputs exceed 20M in maximum root.

**Four-row limit.** Take distinct scaled rows with either sign, cancelling
only opposite terms with equal roots. Each pair can cancel at most twice
by the ratio index (including the repeated-root case). If two rows cancel
twice, no third distinct scaled row can meet two of the six leftovers:
the script checks all nine cross ratios are absent, and the six within-row
ratios occur only at the original coordinate pairs, fixing the same scale.
So four rows permit at most six cancellations: one per pair, or two in a
double match, at most one more per other row against its leftovers, and
at most two between those other rows. At least eight of 20 terms survive.
Thus no 2+2 or 3+3 that way; an odd number of rows cannot balance term counts.

## Independent block check

Take two blocks of two or three coordinates, each drawn without replacement
from one row, top allowed. Scale the blocks independently by arbitrary
positive integers. For equal term counts after rearrangement it suffices to
compare like signs: `++`, `-+`, `+++`, `-++` (orient differences positively;
try every negative position in triples). Deduplicate within each row.
Drop internal cancellations; a collapsed mixed triple is a single fourth
power, also tested via the representative 1.

For nonzero signed sums U,V, matching requires equal signs and a fourth-power
ratio. For each small prime p in the script, strip all p factors from each
absolute value. Raising the units to `(p-1)/4` modulo p gives the same residue
for any match, since fourth powers of units map to 1. Compare **every** pair
within each signature, using integer fourth roots of the reduced numerator
and denominator and checking the scaled equality exactly. Unequal-scale
controls use `59^4+158^4=133^4+134^4` in both pair orientations.

Result: no nontrivial 2+2, and precisely the same 13 normalized 3+3
identities. This does not search arbitrary combinations from the pool of
all roots, larger constructions, or all equal sums bounded by 20M.
