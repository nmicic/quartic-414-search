# A signed quartic search for k = 3/5

**No match for 1 <= e <= 2,150,000,000** in the completed search blocks
as of 25 December 2026. This includes $e=2^{31}$.
We looked for primitive integers with no zero summands satisfying both

$$
a^4+b^4+c^4+d^4=e^4,\qquad 125(e-a)=27(b+c+d).
$$

The second equation singles out $a$. For example, replacing $b$ by
$-b$ leaves the fourth powers unchanged but subtracts $54b$ from the
right side of the linear equation. We keep signs and sort only
$b,c,d$ by signed value. The gcd of all five entries must be one.

A [46-digit example, row 63](https://mathoverflow.net/q/515455/88524)
shows that a solution exists. How small can the target be? The search
gives a computational lower bound, not a minimum or a proof of
nonexistence. The [general catalog](../../data/primitive-20m.csv) still
ends at 20,000,000. The [9/7 family](../cube-families/README.md) has a
different linear constraint.

## Why this search is smaller

Since 27 and 125 are coprime and $|a|<e$, write

$$
a=e-27t,\qquad S=b+c+d=125t,\qquad t>0.
$$

The inequality $S^4\le27(e^4-a^4)$ bounds $t$.
For each $(e,t)$ the [residue filters](FILTERS.md) leave arithmetic
progressions of possible $b$. For a survivor set $s=S-b$ and
$F=e^4-a^4-b^4$. Two square tests suffice:

$$
H^2=(F+s^4)/2,\qquad T^2=4H-3s^2,\qquad (c,d)=((s-T)/2,(s+T)/2).
$$

Indeed $H=c^2+cd+d^2$ and $T=|c-d|$. Check parity, the original
equations, nonzero roots and primitivity before accepting a row.
This avoids enumerating unrelated quartic identities.

## Evidence

| Completed work | Count |
|---|---:|
| Contiguous target blocks | 85 |
| Checkpoint intervals in $t$ | 1,429,123 |
| Candidate positions before residue sieving | 2,016,155,901,955,861,417 |
| Sieve survivors | 6,068,444,816,887 |
| Accepted rows | 0 |

The [coverage table](coverage-31bit.csv) records the inclusive endpoints,
maximum $t$, checkpoint width, counts, summed worker seconds and digests.
Each block partitions $1\le t\le t_{\max}$ for **all** its targets.
A partial block does not certify any prefix of its target range.
We excluded unfinished blocks and a completed block beyond a gap.

For each historical block we checked the executable hash, plan, exact
checkpoint grid, receipt digests and counters, and the empty merged CSV.
The receipt digest is SHA-256 of the concatenated raw 32-byte SHA-256
digests of the checkpoint JSON files, ordered by increasing $t$.
It identifies the archived run, including timings. Rebuilds need not
have identical digests. The original executables and raw receipts are
not part of this release. Checking the coverage table cannot establish
that the solver missed nothing.

Two additional checks use different paths:

* All signed placements of the 92,026 catalog rows through 20M were
  tested directly, with no match.
* In 20,000,001 through 25,000,000 all 45 checkpoints agreed between
  CPU and CUDA, including counters. These implementations share code.
  There was no complete independent CPU replay through 2.15 billion.

## Reproduce

Run from `research/k35/`. The first three commands need only Python 3.9+
and the standard library. They verify the known seed, scan the public
catalog and test the coverage grid, signed reconstruction and restart
logic. They do not repeat the large search.

~~~sh
python3 -B reference.py seed
python3 -B reference.py catalog
python3 -B -m unittest discover
~~~

For a small CPU run on Linux, use GCC with C++17, OpenMP, GMP and its
C++ headers. Build on the machine that will execute the program.

~~~sh
mkdir -p build
g++ -x c++ -O3 -std=c++17 -fopenmp search.cu -o build/cpu
g++ -x c++ -O3 -std=c++17 -fopenmp -DK35_WIDE -DK35_DIRECT search.cu -lgmpxx -lgmp -o build/gmp
export OMP_NUM_THREADS=4
python3 -B check_workers.py build/cpu build/gmp
python3 -B jobs.py build/gmp build/small 1 100000 --chunk 512
python3 -B jobs.py build/gmp build/small 1 100000 --chunk 512 --audit
~~~

The small run covers $t=1,\ldots,1790$ in four checkpoints. The totals
are 50,432 pairs, 101,425 progressions, 16,521,950 candidate positions,
41 survivors and no match. The known-seed probe supplies a progression
to the final tests; it does not search up to a 46-digit target.

## CUDA replay

The current [32-bit worker](u32.hpp) supports $e\le2^{32}-1$.
This is a program limit, not a coverage claim. Earlier blocks used
several builds. The worker below can replay the same ranges using
the current source. Use Linux with 64-bit long, nvcc, OpenMP and GMP.
The example targets an RTX 5090. The optional arithmetic and retry
tests compare against GMP, including cases near the unsigned limit.
Build `build/gmp` as shown above before running `check_u32.py`.

~~~sh
mkdir -p build
nvcc -O3 -std=c++17 -arch=sm_120 -DK35_DEVICE -DK35_U32 -Xcompiler=-fopenmp search.cu -lgmpxx -lgmp -o build/u32
nvcc -O3 -std=c++17 -arch=sm_120 -DK35_DEVICE -DK35_U32 -DK35_CAPACITY=1 -Xcompiler=-fopenmp search.cu -lgmpxx -lgmp -o build/retry32
nvcc -O3 -std=c++17 -arch=sm_120 -DK35_DEVICE -DK35_U32 -Xcompiler=-fopenmp check_arithmetic.cu -lgmpxx -lgmp -o build/arithmetic
build/arithmetic
(cd build && python3 -B ../check_u32.py)
python3 -B jobs.py build/u32 build/gpu-small 1 100000 --chunk 512 --persistent
~~~

For a larger replay, choose one row of the coverage table and use
its `lo` and `hi` with a fresh output directory and a checkpoint width
of at most 2,048. Repeat the same command after interruption. The
[runner](jobs.py) checks the executable and plan before reusing a
checkpoint. Add `--audit` to validate a completed directory without
launching a new search. Only the complete set of blocks can reproduce
the bound.
