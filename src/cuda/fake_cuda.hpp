#pragma once
// Enough of the CUDA runtime to compile and run backend_cuda.cu and
// linebench.cu with g++. "Device" memory is host memory, and a kernel launch
// runs its blocks on OpenMP threads, each block's threads one after another.
// This exercises the logic of the CUDA files and the device branch of
// kernel.hpp. It says nothing about speed or about the real CUDA calls.
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <omp.h>

#define __CUDACC__ 1
#define __global__
#define __launch_bounds__(...)
#define __device__
#define __host__
#define __forceinline__ inline

typedef int cudaError_t;
enum { cudaSuccess=0 };
enum cudaMemcpyKind { cudaMemcpyHostToDevice, cudaMemcpyDeviceToHost };
struct cudaDeviceProp { char name[256]; size_t totalGlobalMem; int multiProcessorCount; };

inline cudaError_t cudaSetDevice(int) { return cudaSuccess; }
inline cudaError_t cudaGetDeviceProperties(cudaDeviceProp* p,int) {
    std::strcpy(p->name,"host shim");
    p->totalGlobalMem=0;
    p->multiProcessorCount=1;
    return cudaSuccess;
}
inline cudaError_t cudaMemGetInfo(size_t* free_bytes,size_t* total_bytes) {
    *free_bytes=*total_bytes=(size_t)1<<46;
    return cudaSuccess;
}
inline cudaError_t cudaMalloc(void** p,size_t n) {
    return posix_memalign(p,64,n ? n : 64) ? 2 : cudaSuccess;
}
inline cudaError_t cudaFree(void* p) { std::free(p); return cudaSuccess; }
inline cudaError_t cudaMemcpy(void* to,const void* from,size_t n,cudaMemcpyKind) {
    std::memcpy(to,from,n);
    return cudaSuccess;
}
inline cudaError_t cudaMemset(void* to,int value,size_t n) { std::memset(to,value,n); return cudaSuccess; }
static constexpr int stream=0;
inline cudaError_t cudaMemsetAsync(void* to,int value,size_t n,int) { return cudaMemset(to,value,n); }
inline cudaError_t cudaMemcpyAsync(void* to,const void* from,size_t n,cudaMemcpyKind k,int) {
    return cudaMemcpy(to,from,n,k);
}
inline cudaError_t cudaDeviceSynchronize() { return cudaSuccess; }
inline cudaError_t cudaGetLastError() { return cudaSuccess; }
inline const char* cudaGetErrorString(cudaError_t) { return "host shim"; }

inline unsigned long long __umul64hi(unsigned long long a,unsigned long long b) {
    return (unsigned long long)(((unsigned __int128)a*b)>>64);
}
inline int __ffsll(long long x) { return __builtin_ffsll(x); }
inline unsigned atomicAdd(unsigned* p,unsigned v) { return __atomic_fetch_add(p,v,__ATOMIC_RELAXED); }
inline unsigned long long atomicAdd(unsigned long long* p,unsigned long long v) {
    return __atomic_fetch_add(p,v,__ATOMIC_RELAXED);
}

struct q414_dim { unsigned x, y, z; };
static thread_local q414_dim blockIdx, threadIdx, blockDim, gridDim;

template<class F,class... A>
void q414_launch(F kernel,unsigned blocks,unsigned threads,A... args) {
#pragma omp parallel for schedule(dynamic,4)
    for (long long b=0;b<(long long)blocks;++b) {
        blockDim.x=threads;
        gridDim.x=blocks;
        blockIdx.x=(unsigned)b;
        for (unsigned t=0;t<threads;++t) {
            threadIdx.x=t;
            kernel(args...);
        }
    }
}
#define Q414_LAUNCH(kernel,blocks,threads,...) q414_launch(kernel,blocks,threads,__VA_ARGS__)
