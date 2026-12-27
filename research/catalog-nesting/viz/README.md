# Power splits

[Open the catalog](https://nmicic.github.io/quartic-414-search/research/catalog-nesting/viz/index.html) · [Open symbolic families](https://nmicic.github.io/quartic-414-search/research/catalog-nesting/viz/index.html#families)

This is a companion to the [positive nesting census](../README.md).
The default 20M view also allows zero terms and includes scaled identities.

Open [index.html](index.html) from a local checkout in a modern browser. Keep it with
the CSS and JavaScript files from this directory. Both views work offline
without a server, installation or internet connection.

## Symbolic families

The second tab uses the signed 9/7 seed to specify families of positive
integer trees. The root is fixed within a construction. For example, the
seven-prime tree has 88 leaves. Collapse a branch, or choose a bar in the
distribution to see a tree with that many leaves. The calculation counts
all stopping choices for that size, not just the one shown. Branch views
change the diagram; the counts still describe the whole tree.

**Certificate** replays the finite checks. The [mathematical note](../FAMILIES.md)
gives the argument for infinitely many targets and higher prime powers.
The unbounded constructions use a display limit of 24 extra splits.
Neither the symbolic calculations nor their counts enter the catalog view.

## Try it

- Select **1,412⁴** in the opening equation. Four leaves become seven, and
  their sum still equals **890,686,361,008,161**. Select the totals for the
  arithmetic. The path above the equation takes you back to an earlier split.
- Use **Choice** to replace a whole equation. **Reduce** divides all five
  roots for inspection. The tree and totals always use the original scale.
- **Near symmetry** compares the outer and inner pairs for 14,314,293.
  **Quaternion** follows the selected equation, including its scale. It uses
  the roots for squares and their squares for fourth powers. See the
  [shape comparison](#quaternion-shapes) for the distinction
  between a fixed shape and a shared direction.
- Try **Four branches** → **Expand next level** → **Shared nodes**. The 16
  terms have 10 different roots. Select a shared node to inspect or change
  individual paths. Each zero still has its own place.
- **Six levels** follows one branch and keeps its siblings. **Build a tree**
  uses a scaled identity to construct up to three full levels and 64 leaves.
  The construction is independent of the snapshot statistics. Diagrams stop
  at 113 occurrences, enough for the longest supplied path with its siblings.

Drag to pan. With the diagram focused, use the arrows, **+**, **−** and
**F** to move, zoom and fit. **Tab** visits controls, **Enter** or **Space**
activates them, and **Ctrl/⌘ Z** undoes a change. **Reset** starts the current
example again. **How it works** includes an equation for each exponent.

## Data coverage

The small snapshots are exhaustive through roots 32, 80, 360 and 150 for
exponents 2, 3, 4 and 5 respectively. The four larger quartic
snapshots use the [20M positive catalog](../../../data/primitive-20m.csv)
and the [six primitive triples](../../../p0088/check.py) with a zero
([Bernstein, section 9](https://doi.org/10.1090/S0025-5718-00-01219-9)).
For each cutoff, include every multiple up to that cutoff. All counts
depend on the completeness of those tables. Each large view bundles
selected examples and their descendants, not every root in the census.

Through 20 million, 813,713 distinct roots have 854,526 equations in
this nonnegative data set. For instance, 18,590,607 has six choices.
A selected example can have different incoming parents when the cutoff
changes. The most frequent nonzero child at 20M is 1,285,200 with 54
distinct parents; five are shown. Each parent counts only once even
if the child occurs repeatedly. Depth counts splits along a longest path.

The original [positive nesting census](../README.md#what-counts) counts
trees, not just tops or equations, and excludes zeros. A split adds
three terms. A deep tree does not determine a four-term minimum or
settle [P-0088](../../../p0088/README.md).

## Quaternion shapes

For a fourth-power split, use the squared roots in descending order
as the four coordinates. The squared length of that vector is the
original fourth power. The viewer compares the outer and inner sums,
then shows the signed product, its absolute values and the projected
direction given by the three successive differences divided by their gcd.
Adding a constant to all coordinates preserves those differences.

Among 92,032 primitive equations through 20M (92,026 positive and six
with zero), the smallest relative difference between outer and inner
sums is at 14,314,293. The 92,032 projected directions are all distinct
in this finite set. This comparison does not imply uniqueness beyond it.

## Rebuild and test

Run from this directory with Python 3.9+ and Node.js. The Python checks
read the public catalog from this checkout. `bundle.py` without `--check`
regenerates `snapshots.js`. The round-trip test also rebuilds the data.

~~~sh
python3 -B bundle.py --check
python3 -B test_bundle.py
node test-model.cjs
node test-families.cjs
~~~

The optional browser tests require Node with `playwright-core` available.
Use installed Chrome or set `CHROME_PATH`. The second command uses Playwright
WebKit or `WEBKIT_PATH`. Both runs load the file offline and check desktop
and touch layouts.

```sh
node test-browser.cjs
node test-browser.cjs --webkit
```
