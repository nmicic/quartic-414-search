// -DK35_U32 -DK35_DEVICE. Reuse GMP generation and verification, but
// represent the device-side convex bound exactly through UINT32_MAX.
constexpr Root fast_limit=4294967295LL;
using W=unsigned __int128;

HD static W root4(Root x) {
    // |x| <= 2^32-1, even for signed b.
    U square=U(x)*U(x);
    return W(square)*square;
}

HD static bool outside32(Root b,Root sum,W delta) {
    W b4=root4(b);
    if (b4>delta) return true;
    // s^2 may need 66 bits. Compare s^4 to 8*(delta-b^4) as
    // (high,low) limbs without ever storing either side in 128 bits.
    Root s=sum-b;
    W y=W(I(s)*s), diff=delta-b4;
    U h=U(y>>64), l=U(y);
    W low=W(l)*l;
    W cross=W(2*h)*l+(low>>64);
    U high=h*h+U(cross>>64);
    W bottom=(cross<<64)|U(low);
    U bound=U(diff>>125);
    return high!=bound ? high>bound : bottom>(diff<<3);
}

HD static Root residue32(Crt coeff,Root e,Root adjustment,Crt step) {
    // coeff < step <= 135*t < 2^34. Split e if the product might
    // exceed a signed 64-bit word. The split path needs at most 52 bits.
    Root x;
    if (coeff<2147483647LL-4) x=coeff*e+adjustment;
    else x=(coeff*(e>>16)%step)*65536+coeff*(e&65535)+adjustment;
    Root r=x%step;
    return r<0 ? r+step : r;
}

template<class Worker,class Rules>
HD static void pair_jobs(Worker &eng,const Rules &plan,int t,Root e) {
    Root a=e-27LL*t, sum=125LL*t;
    if ((t&3)==2 && ((e+a)&7)!=4) return;
    if (t%11 && ((e-2*t)%11==0 || (e-6*t)%11==0)) return;
    if (t%29 && ((e-11*t)%29==0 || (e-16*t)%29==0 || (e+t)%29==0)) return;
    for (int i=0;i<plan.nprimes;++i) if (e%plan.primes[i]==0) return;
    ++eng.stats.pairs;
    W delta=root4(e)-root4(a);
    Root lo=1-e,hi=e-1,l=sum/3,r=l;
    if (sum-2*hi>lo) lo=sum-2*hi;
    for (int i=0;i<6;++i) {
        Root mid=lo+(l-lo)/2;
        (outside32(mid,sum,delta)?lo:l)=mid;
        if (!plan.smallest) {
            mid=r+(hi-r+1)/2;
            (outside32(mid,sum,delta)?hi:r)=mid;
        }
    }
    if (plan.smallest) hi=sum/3;
    for (int j=0;j<plan.ncoeff;++j) {
        Root first=lo+residue32(plan.coefficient[j],e,plan.offset-lo,plan.step);
        // step >= 5, so n <= 1+2*(2^32-1)/5 fits a signed int.
        if (first<=hi) eng.add(e,t,first,plan.step,int((hi-first)/plan.step+1));
    }
}

struct Plan {
    Crt step,offset;
    bool smallest;
    std::vector<Crt> coeff,coprime;
    explicit Plan(const WidePlan &p): step(p.step.get_si()),offset(p.offset.get_si()),smallest(p.smallest) {
        if (p.step<5 || p.step>=(1UL<<34) || p.offset<0 || p.offset>=p.step)
            throw std::runtime_error("invalid CRT plan");
        for (const Z &c:p.coeff) {
            if (c<0 || c>=p.step) throw std::runtime_error("invalid coefficient");
            coeff.push_back(c.get_si());
        }
        for (const Z &q:p.coprime) {
            if (q<2 || q>long(fast_limit)) throw std::runtime_error("invalid prime");
            coprime.push_back(q.get_si());
        }
    }
};

template<class Submit>
static void generate32(Submit &submit,Root lo,Root hi,int first,int last) {
    static_assert(sizeof(long)>=8,"GMP conversion requires a 64-bit long");
    auto emit=[&](const WidePlan &plan,const Z &t,const Z &e,int stride,const Z &end) {
        submit(Plan(plan),int(t.get_si()),e.get_si(),stride,int((end.get_si()-e.get_si())/stride+1));
    };
    for (int t=first;t<=last;++t) generate(emit,long(lo),long(hi),t);
}

static void check(Hit h,std::vector<Row> &rows) {
    Progression::check(long(h.e),h.t,long(h.b),1,0,rows);
}
struct HostSink {
    U count=0;
    std::vector<Row> rows;
    void put(Hit h) { ++count; check(h,rows); }
};

#include "device.hpp"

static bool cell32(DeviceRun &worker,Root lo,Root hi,int first,int last,bool serve) {
    if (lo<1 || hi<lo || hi>fast_limit || first<1 || last<first || last>3*(hi-1)/125)
        return false;
    worker.run(lo,hi,first,last);
    auto &rows=worker.rows;
    std::sort(rows.begin(),rows.end());
    rows.erase(std::unique(rows.begin(),rows.end()),rows.end());
    for (const auto &r:rows)
        std::cout<<r[1]<<","<<r[2]<<","<<r[3]<<","<<r[4]<<","<<r[0]<<"\n";
    auto &s=worker.stats;
    if (serve) std::cout<<"done "<<lo<<" "<<hi<<" "<<first<<" "<<last<<" ";
    std::ostream &out=serve?std::cout:std::cerr;
    out<<"k35 pairs="<<s.pairs<<" progressions="<<s.progressions
       <<" candidates="<<s.candidates<<" survivors="<<s.survivors
       <<" count="<<rows.size()<<"\n";
    return std::cout.flush() && out.flush();
}

int main(int argc,char **argv) {
    if (argc==2 && std::string(argv[1])=="--serve") {
        DeviceRun worker;
        Root lo,hi;
        int first,last;
        while (std::cin>>lo) {
            if (!(std::cin>>hi>>first>>last) || !cell32(worker,lo,hi,first,last,true)) return 2;
        }
        return std::cin.eof()?0:2;
    }
    if (argc!=5) return 2;
    long v[4];
    for (int i=0;i<4;++i) {
        char *end=nullptr;
        errno=0;
        v[i]=std::strtol(argv[i+1],&end,10);
        if (errno || *end || v[i]<1 || v[i]>(i<2?fast_limit:2147483647)) return 2;
    }
    DeviceRun worker;
    return cell32(worker,v[0],v[1],int(v[2]),int(v[3]),false)?0:2;
}
