#include "Fixture.h"
#include <fstream>
#include <iostream>

int main(int argc,char** argv) {
    if(argc!=2) return 1;
    constexpr int rate=48000;
    rk::Signal x=fixture::testSignal(rate,14,true,.035);
    for(auto& y:x) y=std::round(y*8388607.f)/8388607.f;
    auto result=rk::analyse(x,rate);
    if(result.groups.size()!=2) return 2;
    for(auto& g:result.groups) {
        std::cout<<g.repetitions<<" hits, "<<g.takes.size()<<" takes\n";
        if(g.repetitions!=7 || g.takes.size()!=5) return 3;
    }
    rk::Bank raw{rate,"fixture",{{1,x,{x}}}};
    rk::Settings p; p[rk::Gain]=0; p[rk::FadeIn]=0; p[rk::FadeOut]=0;
    auto data=rk::wav24(rk::Clip(&raw,p));
    std::ofstream f(argv[1],std::ios::binary);
    f.write(reinterpret_cast<const char*>(data.data()),std::streamsize(data.size()));
    return f.good()?0:4;
}
