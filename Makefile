CXXFLAGS ?= -O3 -march=native -std=c++17 -Wall -Wextra
OPENMP ?= -fopenmp
COMMON = src/common
HOST_FLAGS = $(CPPFLAGS) -I$(COMMON) $(CXXFLAGS) $(OPENMP)

.PHONY: cpu cuda emulation test test-campaign test-cuda p0088 check
cpu: build/search414 build/band414

cuda:
	sh src/cuda/build.sh cuda

emulation:
	sh src/cuda/build.sh emulation

build/search414: src/cpu/main.cpp $(COMMON)/sieve.hpp
	mkdir -p build
	$(CXX) $(HOST_FLAGS) $< -o $@

test: cpu
	OMP_NUM_THREADS=2 python3 -B tests/test.py
	python3 -B -m unittest discover -s research/k35

test-campaign: emulation cpu
	python3 -B tests/test_campaign.py
	python3 -B tests/test_cpu_audit.py

test-cuda: cuda cpu
	python3 -B tests/test_campaign.py --gpu

build/band414: src/cpu/band414.cpp src/cpu/search.hpp $(COMMON)/bands.hpp $(COMMON)/sieve.hpp
	mkdir -p build
	$(CXX) $(HOST_FLAGS) -DQ414_AUDIT $< -o $@

p0088: build/offset build/certify build/first build/replay18

build/%: p0088/%.cpp $(COMMON)/sieve.hpp
	mkdir -p build
	$(CXX) $(HOST_FLAGS) $< -o $@

check: test p0088
	python3 -B verify.py
	python3 -B research/catalog-structure/sparse.py
	./build/first --test
	python3 -B verify.py --replay 98945
