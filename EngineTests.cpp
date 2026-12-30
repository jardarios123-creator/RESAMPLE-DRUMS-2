#include "Fixture.h"
#include <iostream>
#include <fstream>
#include <thread>
#include <stdexcept>
#include <cstring>
#define CHECK(expr) do { if(!(expr)) throw std::runtime_error(#expr); } while(false)
using namespace rk;
double error(const Signal& x,int fs) {
    // Estimate the time offset, then measure error against a known clean target.
    double best=1e10;
    for(int delay=-fs/50;delay<=fs/50;delay+=std::max(1,fs/24000)) {
        double e=0;
        for(int i=0;i<int(x.size()) && i<fs/5;i+=9) {
            double d=x[i]-fixture::pulse(double(i-delay)/fs);
            e+=d*d;
        }
        best=std::min(best,e);
    }
    return best;
}
int main(int argc,char** argv) try {
    CHECK(analyse({},48000).groups.empty());
    CHECK(analyse(Signal(24000,0),48000).groups.empty());
    CHECK(analyse(Signal(24000,1),0).groups.empty());
    CHECK(analyse(fixture::testSignal(48000),48000,[](float){return false;}).groups.empty());
    for(int n:{240, 241, 1000, 2048, 4101, 19500}) {
        Signal x(n,0); x.back()=.5f; x[1]=std::nanf("");
        CHECK(!analyse(x,48000).groups.empty());
    }
    for(int fs:{8000,44100,48000,96000,192000}) {
        auto b=analyse(fixture::testSignal(fs,1,false,0),fs);
        CHECK(!b.groups.empty());
        auto& g=b.groups[0];
        CHECK(g.takes.size()==1);
        CHECK(g.clean.size()>size_t(fs/6));
        CHECK(error(g.clean,fs)<.8);
        auto impulse=Signal(size_t(fs/3),0);
        for(size_t i=0;i<impulse.size();++i) impulse[i]=fixture::pulse(double(i)/fs);
        auto edge=analyse(impulse,fs);
        CHECK(!edge.groups.empty());
        CHECK(edge.groups.front().clean.size()>=size_t(fs/5));
    }
    std::cout<<"Single shots and file boundaries OK\n";
    for(int fs:{44100,48000}) {
        auto b=analyse(fixture::testSignal(fs,14,true,.035),fs);
        std::cout<<"Two types "<<fs<<" Hz: ";
        for(const auto& g:b.groups) std::cout<<g.repetitions<<" ";
        std::cout<<"\n";
        CHECK(b.groups.size()==2);
        CHECK(b.groups[0].repetitions>=5 && b.groups[1].repetitions>=5);
    }
    for(int rate:{44100,48000,96000}) {
        auto signal=fixture::testSignal(rate,16,false,.005);
        for(size_t i=0;i<signal.size();++i) {
            const double t=double(i)/rate;
            signal[i]+=float(.12*(std::sin(6.28318530718*64.21*t)+.37*std::cos(3564*t)));
        }
        auto result=analyse(std::move(signal),rate);
        CHECK(result.groups.size()==1);
        CHECK(result.groups.front().repetitions==16);
        CHECK(result.groups.front().clean.size()>size_t(.32*rate));
    }
    std::cout<<"Sustained low-frequency interference OK\n";
    constexpr int fs=48000;
    auto b=analyse(fixture::testSignal(fs),fs);
    b.name="Test.wav";
    CHECK(b.groups.size()==1);
    auto& g=b.groups.front();
    CHECK(g.takes.size()==5);
    CHECK(g.repetitions>=10);
    auto improvement=10*std::log10(error(g.takes[0],fs)/error(g.clean,fs));
    std::cout<<"12 repeats, synthetic white noise: error reduction "<<improvement<<" dB\n";
    CHECK(improvement>5);
    Settings p;
    Clip c(&b,p); CHECK(c.length()>9000);
    auto wav=wav24(c);
    CHECK(wav.size()==44+size_t(c.length())*3+size_t(c.length()%2));
    CHECK(std::memcmp(wav.data(),"RIFF",4)==0 && wav[34]==24 && wav[22]==1);
    Voice v; v.trigger(1,fs,fs);
    for(int i=0;i<c.length();++i) {
        float x=v.tick(c); CHECK(std::isfinite(x));
        int k=44+3*i;
        int encoded=wav[k]|(wav[k+1]<<8)|(wav[k+2]<<16);
        if(encoded>=8388608) encoded-=16777216;
        CHECK(std::abs(x-encoded/8388607.f)<2e-7f);
    }
    CHECK(v.tick(c)==0);
    for(double rate:{44100.,48000.,96000.}) {
        v.trigger(.8f,fs,rate);
        for(int i=0;i<int(c.length()*rate/fs)+2;++i) CHECK(std::abs(v.tick(c))<=1.f);
        CHECK(v.fraction(c)<0);
    }
    if(argc>1) {
        auto dump=[](std::string path,const Bytes& bytes) {
            std::ofstream f(path,std::ios::binary);
            f.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
            CHECK(f.good());
        };
        dump(std::string(argv[1])+"/clean.wav",wav);
        Settings dry; dry[Blend]=0; dump(std::string(argv[1])+"/original.wav",wav24(Clip(&b,dry)));
    }
    p[Start]=11; p[End]=70; p[CurveIn]=2; p[FadeOut]=75;
    Clip trimmed(&b,p); CHECK(trimmed.length()<c.length() && trimmed.sample(0)==0);
    CHECK(trimmed.sample(trimmed.length()-1)==0);
    auto bytes=saveState(&b,p); Bank restored; Settings pp;
    CHECK(readState(bytes.data(),bytes.size(),restored,pp));
    CHECK(pp.v==p.v && b.name==restored.name);
    CHECK(wav24(Clip(&restored,pp))==wav24(trimmed));
    for(size_t i=0;i<bytes.size();i+=347) CHECK(!readState(bytes.data(),i,restored,pp));
    bytes[0]=0; CHECK(!readState(bytes.data(),bytes.size(),restored,pp));
    Exchange pipe; std::atomic<bool> done{false};
    std::thread reader([&]{
        while(!done.load()) {
            auto ptr=pipe.acquire();
            if(ptr) CHECK(ptr->rate==48000 && ptr->name.size()==512);
            pipe.release();
        }
    });
    for(int j=0;j<20000;++j) {
        auto a=std::make_shared<Bank>(); a->rate=fs; a->name=std::string(512,'x');
        pipe.publish(a);
    }
    done=true; reader.join();
    std::cout<<"Playback, WAV, save/restore, concurrent publication OK\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr<<"Failed: "<<e.what()<<"\n"; return 1;
}
