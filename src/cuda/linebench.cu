// How many random table lines per second can this card read, at the table
// size the search needs? This is a microbenchmark, not a throughput bound.
//
//   linebench GIB [READS_PER_THREAD] [THREADS] [DEVICE]
//
// With -DQ414_SHIM it compiles with g++ against
// fake_cuda.hpp, which only checks that the program is coherent.
#ifdef Q414_SHIM
#include "fake_cuda.hpp"
#else
#include <cuda_runtime.h>
#define Q414_LAUNCH(kernel,blocks,threads,...) kernel<<<(blocks),(threads)>>>(__VA_ARGS__)
#endif
#include <chrono>
#include <cstdio>
#include <cstdlib>

typedef unsigned long long word;

__device__ __forceinline__ word mix(word z) {
    z=(z^(z>>30))*0xbf58476d1ce4e5b9ULL;
    z=(z^(z>>27))*0x94d049bb133111ebULL;
    return z^(z>>31);
}

__global__ void q414_fill(word* table,word words) {
    const word id=(word)blockIdx.x*blockDim.x+threadIdx.x;
    for (word i=id;i<words;i+=(word)gridDim.x*blockDim.x) table[i]=mix(i);
}

// Each thread reads `reads` random lines; `width` is how many of the eight
// 64-bit words of a line it touches (8 = whole line, 4 = first half).
__global__ void q414_probe(const word* table,word lines,unsigned reads,unsigned width,word* sink) {
    const word id=(word)blockIdx.x*blockDim.x+threadIdx.x;
    word x=mix(id+0x243f6a8885a308d3ULL), acc=0;
    for (unsigned i=0;i<reads;++i) {
        x=mix(x+0x9e3779b97f4a7c15ULL);
        const word* line=table+8*__umul64hi(x,lines);
        for (unsigned j=0;j<width;++j) acc+=line[j];
    }
    atomicAdd(sink,acc);
}

static void check(cudaError_t e,const char* what) {
    if (e==cudaSuccess) return;
    std::fprintf(stderr,"CUDA failure in %s: %s\n",what,cudaGetErrorString(e));
    std::exit(3);
}
static double now() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

int main(int argc,char** argv) {
    if (argc<2) { std::fprintf(stderr,"usage: linebench GIB [READS_PER_THREAD] [THREADS] [DEVICE]\n"); return 2; }
    const double gib=std::atof(argv[1]);
    const unsigned reads=argc>2 ? (unsigned)std::atoll(argv[2]) : 256;
    const unsigned long long threads=argc>3 ? std::strtoull(argv[3],nullptr,10) : (1ULL<<22);
    const int device=argc>4 ? std::atoi(argv[4]) : 0;
    if (!(gib>=64.0/1073741824 && gib<65536) || !reads || !threads || threads>(1ULL<<31)) {
        std::fprintf(stderr,"bad arguments\n"); return 2;
    }
    check(cudaSetDevice(device),"cudaSetDevice");
    cudaDeviceProp prop;
    check(cudaGetDeviceProperties(&prop,device),"cudaGetDeviceProperties");
    const word lines=(word)(gib*1073741824.0/64.0), words=8*lines;
    size_t free_bytes=0, total_bytes=0;
    check(cudaMemGetInfo(&free_bytes,&total_bytes),"cudaMemGetInfo");
    if ((size_t)words*8+(1u<<20)>free_bytes) { std::fprintf(stderr,"table does not fit on the device\n"); return 2; }
    void* raw=nullptr;
    check(cudaMalloc(&raw,(size_t)words*8),"table");
    word* table=(word*)raw;
    check(cudaMalloc(&raw,sizeof(word)),"sink");
    word* sink=(word*)raw;
    check(cudaMemset(sink,0,sizeof(word)),"sink");

    const unsigned block=256;
    const word chunk=4096, fillers=(words+chunk-1)/chunk;
    double t=now();
    Q414_LAUNCH(q414_fill,(unsigned)((fillers+block-1)/block),block,table,words);
    check(cudaGetLastError(),"fill launch");
    check(cudaDeviceSynchronize(),"fill");
    std::printf("device=\"%s\" table_gib=%.2f lines=%llu fill_seconds=%.3f\n",prop.name,gib,lines,now()-t);

    const unsigned blocks=(unsigned)((threads+block-1)/block);
    const double total=(double)blocks*block*reads;
    for (int pass=0;pass<2;++pass) {
        for (unsigned width=8;width>=4;width-=4) {
            t=now();
            Q414_LAUNCH(q414_probe,blocks,block,table,lines,reads,width,sink);
            check(cudaGetLastError(),"probe launch");
            check(cudaDeviceSynchronize(),"probe");
            const double seconds=now()-t;
            std::printf("pass=%d bytes_per_read=%u reads=%.3e seconds=%.3f lines_per_second=%.3e\n",
                        pass,width*8,total,seconds,total/seconds);
        }
    }
    word result=0;
    check(cudaMemcpy(&result,sink,sizeof(word),cudaMemcpyDeviceToHost),"sink");
    std::printf("sink=%llu\n",result);
    cudaFree(table);
    cudaFree(sink);
    return 0;
}
