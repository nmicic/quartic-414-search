// Check the device's exact high-limb comparison and CRT against GMP.
#define main worker_main
#include "search.cu"
#undef main
#include <random>

struct Test { Root b,sum,e,a,coeff,step,offset; int outside; Root residue; };
__global__ void test32(Test *d,int n) {
    int i=blockDim.x*blockIdx.x+threadIdx.x;
    if (i>=n) return;
    Test &x=d[i];
    x.outside=outside32(x.b,x.sum,root4(x.e)-root4(x.a));
    x.residue=residue32(x.coeff,x.e,x.offset,x.step);
}
int main() {
    constexpr int n=100000;
    std::mt19937_64 rand(350032);
    std::vector<Test> cases(n);
    for (auto &x:cases) {
        x.e=fast_limit-Root(rand()%2000000000);
        x.a=Root(rand()%x.e);
        x.b=Root(rand()%(2*x.e-1))+1-x.e;
        x.sum=Root(rand()%(2*x.e+1))+x.b;
        x.step=5+Root(rand()%10440000000LL);
        x.coeff=Root(rand()%x.step);
        x.offset=Root(rand()%x.step)-x.b;
    }
    cases[0]={-fast_limit,fast_limit,fast_limit,1,10439999999LL,10440000000LL,13500000000LL};
    cases[1]={0,0,fast_limit,fast_limit,2147483642,10440000000LL,13500000000LL};
    cases[2]={fast_limit,fast_limit,fast_limit,0,1,5,-fast_limit};
    Test *d=allocate<Test>(n);
    cuda_check(cudaMemcpy(d,cases.data(),n*sizeof(Test),cudaMemcpyHostToDevice));
    test32<<<(n+127)/128,128>>>(d,n);
    cuda_check(cudaGetLastError());
    cuda_check(cudaMemcpy(cases.data(),d,n*sizeof(Test),cudaMemcpyDeviceToHost));
    cudaFree(d);
    for (const Test &x:cases) {
        Z e=long(x.e),a=long(x.a),b=long(x.b),s=long(x.sum-x.b);
        bool outside=8*fourth(b)+fourth(s)>8*(fourth(e)-fourth(a));
        Z rem=mod(long(x.coeff)*e+long(x.offset),long(x.step));
        if (outside!=x.outside || rem!=long(x.residue)) return 1;
    }
    std::cout<<n<<" exact device comparisons passed\n";
}
