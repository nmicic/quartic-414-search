#!/bin/sh
# Build the CUDA search and its CPU test backends from the repository root.
#
#   emu414         driver + CPU reference backend           (g++, runs anywhere)
#   shim414        driver + CUDA backend on the host shim   (g++, logic test only)
#   shim_linebench memory benchmark on the host shim        (g++, logic test only)
#   gpu414         driver + CUDA backend                    (needs nvcc, CUDA 11 or later)
#   compact        32-byte buckets, needs Q414_DEVICE_INDEX=1
#   spill          32-byte buckets with per-hash spill bits, same requirement
#   linebench      memory benchmark                         (needs nvcc)
#
# On a Mac: CXX=g++-15 EXTRA="-isysroot $(xcrun --show-sdk-path)"
set -eu
mode=${1:-auto}
case "$mode" in
    auto|emulation) ;;
    cuda) command -v nvcc >/dev/null 2>&1 || {
        echo "nvcc required for CUDA; use make emulation for host-only tests" >&2
        exit 1
    } ;;
    *) echo "usage: $0 [cuda|emulation]" >&2; exit 2 ;;
esac
here=src/cuda
out=build/gpu
mkdir -p "$out"
CXX="${CXX:-g++}"
FLAGS="-O3 -march=native -std=c++17 -fopenmp -Wall -Wextra -Wno-unused-function -Isrc/common ${EXTRA:-}"

$CXX $FLAGS "$here/main.cpp" "$here/backend_cpu.cpp" -o "$out/emu414"
$CXX $FLAGS -DQ414_SHIM "$here/main.cpp" -x c++ "$here/backend_cuda.cu" -o "$out/shim414"
$CXX $FLAGS -DQ414_SHIM -x c++ "$here/linebench.cu" -o "$out/shim_linebench"
built="$out/emu414 $out/shim414 $out/shim_linebench"

if [ "$mode" != emulation ] && command -v nvcc >/dev/null 2>&1; then
    NV="-O3 -std=c++17 ${NVFLAGS:-}"
    if [ -n "${CUDA_ARCH:-}" ]; then NV="$NV -arch=$CUDA_ARCH"; fi
    $CXX $FLAGS -c "$here/main.cpp" -o "$out/main.o"
    nvcc $NV -c "$here/backend_cuda.cu" -o "$out/backend_cuda.o"
    nvcc $NV "$out/main.o" "$out/backend_cuda.o" -o "$out/gpu414" -lgomp
    nvcc $NV -DQ414_COMPACT "$here/backend_cuda.cu" "$out/main.o" -o "$out/compact" -lgomp
    nvcc $NV -DQ414_COMPACT -DQ414_SPILL_MASK "$here/backend_cuda.cu" "$out/main.o" -o "$out/spill" -lgomp
    nvcc $NV "$here/linebench.cu" -o "$out/linebench"
    built="$built $out/gpu414 $out/compact $out/spill $out/linebench"
elif [ "$mode" = auto ]; then
    echo "nvcc not found: skipped gpu414, compact, spill and linebench"
fi
echo "built $built"
