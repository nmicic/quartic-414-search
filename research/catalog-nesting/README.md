# Nesting positive fourth-power splits

**Power splits:** [Explore the catalog](https://nmicic.github.io/quartic-414-search/research/catalog-nesting/viz/index.html) · [Symbolic families](https://nmicic.github.io/quartic-414-search/research/catalog-nesting/viz/index.html#families) · [Offline use and tests](viz/README.md)

The catalog view includes a separate nonnegative data set with zero terms.
The census below and the symbolic constructions use **positive roots only**.

**How many sums can one target support?** In one ordered construction
all 117 nodes have distinct values. Starting with the same four children,
there are **5,679,496 distinct decompositions** obtained by choosing
where to stop, with 4, 7, 10, ..., 88 leaves. Exactly 806,676 have 52 leaves.
These counts concern one tree, not the number of primitive rows at a target.
The [construction and finite checks](FAMILIES.md) also give a separate
argument for every fixed leaf count of the form 4 + 3m. The target may
depend on m. None of these symbolic tops is added to the catalog.

**Can all four children split?** Yes, even with a primitive top and
16 distinct leaves: [a constructive proof of infinitely many](PROOF.md)
uses the extension's 11,723,519 seed. Those tops exceed 20M. The proof
specifies them by a recurrence and checks modular cycles without writing
out the resulting integers. In the bounded catalog no primitive row has
four splittable children, but 15 rows have three. Allowing a scaled top
gives 1,086 different full splits up to common scaling and flattening.

From the repository root, Python 3.9+ (standard library):
~~~sh
python3 -B research/catalog-nesting/full_split.py
python3 -B research/catalog-nesting/census.py --show
~~~
The proof checker is standalone. The census reads the
[20M catalog](../../data/primitive-20m.csv);
omit `--show` for counts and record targets only. It checks the
catalog SHA-256, distinct ordered positive primitive rows,
exact powers, and membership of the proof seeds. These checks do **not**
prove completeness. Witnesses are unconditional; counts, firsts, maxima
and absences describe this catalog, and transfer to all such integer
trees only assuming complete primitive input through the bound.

## What counts

Write `x -> (a,b,c,d)` for $x^4=a^4+b^4+c^4+d^4$. At any node $x$
one may stop or use **each** primitive row of target $e\mid x$, multiplying
its children by $x/e$. This is exhaustive given the input: the children's
gcd divides the parent by fourth powers, so removing it gives a unique
primitive row. Children strictly decrease. A primitive top requires
$x=e$ only at the root. Depth counts splits on a longest path; nested
means depth at least two; full here means exactly two levels, all four
children split once. With $s$ splits there are $1+3s$ leaves.

Children are unordered, with repetitions. For a fixed split with $m_y$
copies of $y$, the tree count is $\prod_y {T(y)+m_y-1 \choose m_y}$,
where $T(y)$ sums over splits at $y$ plus one for stopping. The program
checks enumeration against this recurrence. It separately deduplicates
**flats** by target and sorted leaf multiset, across all trees in each
class. For example, expanding the 353 and 651 rows in either order gives
the same 16 products at 229,803. A common leaf divisor divides every
ancestor, so gcd-one leaves select exactly one scale and are automatic
for primitive tops. The checker recovers both tree and flat totals at
each bound $B$ by weighting gcd-one objects at $x$ by $\lfloor B/x\rfloor$.

## Bounded results

Columns are disjoint **target** ranges. Rows overlap; nested counts
exclude the four-leaf identity itself.

| Quantity | 1..10M | 10M+1..20M |
|---|---:|---:|
| Primitive top rows | 45,866 | 46,160 |
| By splittable children 0 / 1 / 2 / 3 / 4 | 40761 / 4885 / 215 / 5 / 0 | 39909 / 5906 / 335 / 10 / 0 |
| Primitive top rows by maximum depth 2 / 3 / 4 / 5 | 4608 / 470 / 26 / 1 | 5348 / 827 / 72 / 4 |
| Nested primitive tops: targets / trees / flats | 5102 / 6515 / 6514 | 6247 / 8965 / 8961 |
| All splits primitive: trees / maximum depth | 160 / 2 | 147 / 3 |
| Any top: nested trees / flats | 121775 / 119930 | 231305 / 224425 |
| Any top: maximum depth / maximum leaves | 5 / 37 | 6 / 52 |
| Primitive top: maximum leaves | 19 | 25 |
| Gcd-one flats, any top | 45820 | 89053 |
| Full: targets / trees / flats | 558 / 1239 / 840 | 917 / 2381 / 1665 |
| Full gcd-one flats / with four different inner rows | 389 / 7 | 697 / 12 |

**Holding the bound fixed at 20M:** rows through 10M alone generate
215,011 upper-half flats. Set difference gives **9,414** additional flats
with the extension, including four full ones (first 16,305,597).
The depth-six and 52-leaf records use only rows through 10M. In contrast,
all three depth-three trees with every split primitive need rows from
the extension. The first uses *only* extension rows:

~~~text
17243091 -> (276600,11276030,12560960,14750591)
14750591 -> (508940,4126030,11731813,12948100)
11731813 -> (2443716,4270800,8184660,10894565)
~~~

## Further certificates

First primitive tops with one, two, three expandable branches:
5,463 (replace 1,412 using $4\cdot353$), 137,837 and 4,108,277.
First depth five with primitive top, and first depth six with any top,
respectively (arrows follow one child; `--show` gives all siblings):

~~~text
 9708089 ->  5154415 -> 3420585 -> 1386210 ->  494900 -> 490700
10496817 -> 10308681 -> 2664444 -> 2377620 -> 1748160 -> 451840 -> 403200
~~~

First full: $353^2=124609$ by taking the 16 pairwise products of
$(30,120,272,315)$ with itself. First full with distinct leaves:
$353\cdot651$. First gcd-one full with four different inner rows:
**3,174,801**. The top has gcd 119, but the 16 leaves are distinct with
gcd one. Each line below is an exact split:

~~~text
3174801 -> (1194760,2024785,2459968,2606100)
1194760 -> (57400,296800,742000,1146320)
2024785 -> (992200,1160300,1329425,1817120)
2459968 -> (427840,792960,1180032,2419200)
2606100 -> (1589000,1641500,1722000,2206400)
~~~
