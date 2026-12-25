# Reproducing the 20M search

## How a solution is found

For a primitive positive solution, $e$ is odd and not divisible by 5.
Fourth powers are 0 or 1 modulo 16 and modulo 5. Thus an even target
forces every root even, and a multiple of 5 forces every root divisible
by 5. For eligible $e$, exactly one summand is odd and exactly one, say
$r$, is not divisible by 5. They need not be the same summand.

Divide $e^4-r^4$ by 625. If $r$ is even, take the unique odd root among
the other three as $5s$. If $r$ is odd, take their largest as $5s$.
The last pair is $10x,10y$, so the lookup is

$$
T=\frac{e^4-r^4-625s^4}{10000}=x^4+y^4,\qquad 1\le x\le y.
$$

In the second case require $2y\le s$. This convention avoids counting
the same tuple through different pairings. The [band code](src/common/bands.hpp)
partitions $T$ into disjoint half-open intervals so the index need not
hold the full pair table at once. The [GPU kernel](src/cuda/kernel.hpp)
uses residue masks and a fingerprint index. A candidate is not a solution:
the [host](src/cuda/main.cpp) recovers pairs with the
[integer solver](src/common/sieve.hpp), checks the identity, removes scaled copies
and sorts the rows. An overfull hit buffer triggers a split and retry or
an error, not a partial result.

## Native CPU search

Use GCC with C++17, OpenMP and unsigned 128-bit integer support, GNU Make
and Python 3.9+. Run commands from the repository root. On macOS with
Homebrew GCC 15, set these first:

~~~sh
export CXX=g++-15
export EXTRA="-isysroot $(xcrun --show-sdk-path)"
export CXXFLAGS="-O3 -march=native -std=c++17 $EXTRA"
~~~

The [table-free CPU solver](src/cpu/main.cpp) takes inclusive bounds
`LO HI`. The [banded CPU solver](src/cpu/band414.cpp) takes
`EMAX NBANDS INDEX LO HI`. The following two commands after the build
produce the same CSV on standard output; diagnostics go to standard error.

~~~sh
make cpu
./build/search414 1 10000
./build/band414 10000 1 0 1 10000
~~~

For a resumable table-free search, run
`python3 -B src/cpu/run.py 1 10000 runs/small`. The [banded implementation](src/cpu/search.hpp)
keeps a rolling window of prefetched lookups. Its example uses one band
for this small test only. Large ranges require multiple bands to fit the
pair index in memory. An individual band covers only part of the search.

## Small local checks

~~~sh
make check
make test-campaign
~~~

`make check` builds both native CPU solvers and the [P-0088 tools](p0088/README.md),
checks small cases against enumeration and replays height 98,945.
`make test-campaign` runs the [campaign test](tests/test_campaign.py)
in emulation without nvcc. It interrupts and resumes a partitioned search,
compares it with the native CPU solver, CUDA emulator and published
catalog through 60,000, and tests changed plans and corrupt receipts.
The [audit test](tests/test_cpu_audit.py) also checks the scaled counts,
both CPU audit shards, restart after a missing receipt and rejection of
altered counts and probe checksums. Neither test requires a GPU.

## Full GPU campaigns

The original runs used an RTX 5090 with 32 GB of VRAM. Allow roughly
27.6 GiB for the largest device index plus working storage. These are
large searches. Use Linux and a CUDA toolkit supporting the target GPU.
The archived [lower](data/plan-10m.json) and [upper](data/plan-20m.json)
plans specify the options, bands and original binary digest. A local
build need not have the same binary digest.

Both campaigns used the same Linux x86-64 `spill` executable (SHA-256
`d8972856037b04ca42fdae1219bad4d4b2f58f0683128e7b0d796a7b2675d41d`).
The archived executable identifies GCC 11.4.0 and CUDA 12.8.93, targeting
`sm_120`. The [build recipe](src/cuda/build.sh) uses
`-O3 -march=native -std=c++17 -fopenmp` for the host and
`-O3 -std=c++17 -arch=sm_120 -DQ414_COMPACT -DQ414_SPILL_MASK` for
the CUDA backend, linking with `-lgomp`. Use `CUDA_ARCH=sm_120 make cuda`
for the corresponding build from the released sources.

Build on the host that will run the search. With `-march=native`, even
two machines with identical GPUs may require different executables.
Copying a host binary built with AVX-512 to an AVX2-only host caused
an illegal instruction in the small test. Run the test before a full search.

~~~sh
CUDA_ARCH=sm_120 make test-cuda
export OMP_NUM_THREADS=14
python3 -Bu src/cuda/campaign.py build/gpu/spill runs/replay --lo 1 \
  --stage 2000000 5 --stage 4000000 18 --stage 6000000 41 \
  --stage 8000000 72 --stage 10000000 112 --chunk 25000
python3 -Bu src/cuda/campaign.py build/gpu/spill runs/extension
python3 -B verify.py --compare runs/replay runs/extension
python3 -B src/audit/receipts.py runs/replay runs/extension | diff -u data/coverage.csv -
~~~

`make test-cuda` builds the CUDA binaries and runs the small campaign
on the GPU. Use `make cuda` to build only. Both require nvcc. The
[campaign driver](src/cuda/campaign.py) uses `build/gpu/spill` for the
published configuration. Output paths and the receipt format are the
same for the original and reorganized source layouts.

Each band has 80 chunks of 25,000 target roots. The second campaign
defaults to 10,000,001 through 20,000,000. Repeat the identical command
after an interruption. The driver validates saved cells before reuse
and refuses a different binary or plan in the same directory. Use a
new directory for a new build. Each stage produces `LO-HI/solutions.csv`.
The first comparison checks all ten against the [released table](data/primitive-20m.csv).
The second checks each receipt and reproduces the [coverage table](data/coverage.csv).

## Matched search timings

The [CPU audit](src/audit/cpu_audit.py) compares a cell only when both
workers saved a receipt for the same stage, band and target interval.
The comparison checks the primitive rows, pair count, scaled count,
probe count and other search counters before summing the timings.
The table uses all matching cells, including those with no probes.

| Band indices | Cells | Probes | CPU seconds | CUDA seconds | CPU / CUDA |
|---|---:|---:|---:|---:|---:|
| Even | 7,036 | 233,777,704,917,881 | 422,180.483 | 16,584.421 | 25.46x |
| Odd | 3,898 | 180,042,858,415,022 | 319,741.440 | 11,986.271 | 26.68x |
| **Combined** | **10,934** | **413,820,563,332,903** | **741,921.923** | **28,570.692** | **25.97x** |

The CPU workers ran on two AMD Ryzen 7 7700 hosts, each with 8 cores
and 16 OpenMP threads. One NVIDIA GeForce RTX 5090 (32 GB) ran the
CUDA search with 14 host threads. CPU seconds are summed elapsed
intervals across both hosts, not elapsed time with both running at
once and not the sum of individual thread times.

One probe is a candidate pair-sum lookup after sieving, not a distinct
target or a measured memory transaction. Divide total probes by the
corresponding sum of `stats.seconds` to obtain throughput. The combined
speedup is the ratio of the two sums, not the average of cell ratios.
The [CPU](src/cpu/band414.cpp) and [CUDA](src/cuda/main.cpp) timers
include exact hit processing and CSV output. CUDA time includes in-interval
autotuning and host work. Neither timer includes index construction,
per-cell checkpoint checksums or receipt writes.

These are observations from the early extension stages, not an estimate
for the remaining cells. The [audit commands below](#coverage-and-limitations)
report the timings for the matching receipts in a local run. A new search
will produce different timings.

## Coverage and limitations

The original 19,840 lower and 117,440 upper GPU receipts were reconciled
with their stage merges. The [report](data/REPORT.md) gives per-stage
counts and digests. The release includes the plans, not 137,280 raw
receipts or machine-specific binaries. Repeating the commands generates
new receipts. The CPU audit adds optional counters to the band header
and a separate completion marker to the driver; the GPU search logic
is unchanged.

For every positive primitive row, predict the band and cell for each
multiple whose scale is coprime to 10 and greater than 1. The smallest
such scale is 3, so only rows through 6,666,666 are needed. All cell
counts agreed: 132,524 scaled hits in the lower half and 157,602 in
the extension. This checks scaled copies of known rows. It cannot
detect a missed primitive identity above 6,666,666.

The original partial CPU audit matched 10,934 extension cells (8,444
with probes) in the first two stages: 413,820,563,332,903 out of
4,140,467,741,401,869 probes. This was not a random sample. It did
not cover the whole extension. The backends share parts of the
mathematics and implementation. Scaled copies are counted, not retained
individually; matching counts alone would not reveal compensating errors.

To run a new CPU audit against a regenerated GPU campaign, use separate
directories for the two band parities. These are long runs requiring
substantial host memory. Omit `--run build/band414` and `--complete` to
compare only existing receipts.

~~~sh
make cpu
python3 -B src/audit/cpu_audit.py runs/extension runs/even 0 --run build/band414 --complete
python3 -B src/audit/cpu_audit.py runs/extension runs/odd 1 --run build/band414 --complete
~~~
