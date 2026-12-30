#include "Engine.h"
#include <cstring>
#include <limits>

namespace rk {
Clip::Clip(const Bank* bank,const Settings& p) {
    if(!bank || bank->groups.empty()) return;
    family=std::clamp(int(p[Family])-1,0,int(bank->groups.size())-1);
    const auto& g=bank->groups[size_t(family)];
    if(g.takes.empty() || g.clean.empty()) return;
    take=std::clamp(int(p[Take])-1,0,int(g.takes.size())-1);
    dry=&g.takes[size_t(take)]; wet=&g.clean;
    total=int(std::min(dry->size(),wet->size()));
    if(total<2) { total=0; return; }
    rate=bank->rate;
    first=std::clamp(int(std::lround(p[Start]*.01*total)),0,total-2);
    limit=std::clamp(int(std::lround(p[End]*.01*total)),first+2,total);
    mix=p[Blend]*.01f; gain=std::pow(10.f,p[Gain]*.05f);
    in=std::min(float(length()-1),p[FadeIn]*rate*.001f);
    out=std::min(float(length()-1),p[FadeOut]*rate*.001f);
    ci=p[CurveIn]; co=p[CurveOut];
}
float Clip::sample(int i) const {
    if(i<0 || i>=length()) return 0;
    const size_t k=size_t(first+i);
    float x=(*dry)[k]+mix*((*wet)[k]-(*dry)[k]);
    if(i<in) x*=std::pow(i/in,ci);
    if(length()-1-i<out) x*=std::pow((length()-1-i)/out,co);
    return std::clamp(x*gain,-1.f,1.f);
}
Signal Clip::render() const {
    Signal dst(size_t(length()),0);
    for(int i=0;i<length();++i) dst[size_t(i)]=sample(i);
    return dst;
}
void Exchange::publish(std::shared_ptr<const Bank> next) {
    std::lock_guard<std::mutex> guard(lock);
    visible.store(next.get());
    const auto* active=reading.load();
    if(active && active==bank.get()) retired=bank;
    else if(active!=retired.get()) retired.reset();
    bank=std::move(next);
}
std::shared_ptr<const Bank> Exchange::snapshot() const {
    std::lock_guard<std::mutex> guard(lock); return bank;
}
const Bank* Exchange::acquire() {
    const auto* b=visible.load();
    reading.store(b);
    if(b==visible.load()) return b;
    release(); return nullptr;
}
void Voice::trigger(float strength,int sourceRate,double hostRate) {
    if(sourceRate<1 || hostRate<1) { reset(); return; }
    stride=sourceRate/hostRate; velocity=strength; pos=0;
    residual=previous; ramp=rampLength=std::max(1,int(hostRate*.0015));
}
float Voice::tick(const Clip& clip) {
    if(pos<0 || pos>=clip.length()) { pos=-1; previous=0; return 0; }
    int i=int(pos);
    float t=float(pos-i);
    float s=clip.sample(i);
    if(t>0) {
        const float p=clip.sample(i-1), q=clip.sample(i+1), r=clip.sample(i+2);
        s+=.5f*t*((q-p)+t*((2*p-5*s+4*q-r)+t*(3*(s-q)+r-p)));
    }
    s*=velocity;
    if(ramp>0) { s+=residual*(float(ramp)/rampLength); --ramp; }
    pos+=stride;
    return previous=std::clamp(s,-1.f,1.f);
}

namespace {
void put(Bytes& b,uint32_t n,int count=4) {
    for(int i=0;i<count;++i) { b.push_back(uint8_t(n)); n>>=8; }
}
void putFloat(Bytes& b,float x) {
    static_assert(sizeof(float)==4, "Only 32-bit float supported");
    uint32_t n; std::memcpy(&n,&x,4); put(b,n);
}
struct Input {
    const uint8_t* p; size_t left;
    uint32_t get() {
        if(left<4) throw 1;
        uint32_t x=0;
        for(int i=0;i<4;++i) x|=uint32_t(*p++)<<(8*i);
        left-=4; return x;
    }
    float value() {
        float f; auto n=get(); std::memcpy(&f,&n,4);
        if(!std::isfinite(f)) throw 1;
        return f;
    }
};
}
Bytes saveState(const Bank* b,const Settings& s) {
    Bytes bytes{'R','S','K',1};
    for(float x:s.v) putFloat(bytes,x);
    if(!b || b->groups.empty()) { put(bytes,0); return bytes; }
    put(bytes,uint32_t(b->groups.size())); put(bytes,uint32_t(b->rate));
    const auto n=std::min(b->name.size(),size_t(1024));
    put(bytes,uint32_t(n));
    bytes.insert(bytes.end(),b->name.begin(),b->name.begin()+n);
    for(auto& g:b->groups) {
        put(bytes,uint32_t(g.repetitions)); put(bytes,uint32_t(g.takes.size()));
        put(bytes,uint32_t(g.clean.size()));
        for(float x:g.clean) putFloat(bytes,x);
        for(const auto& d:g.takes) for(float x:d) putFloat(bytes,x);
    }
    return bytes;
}
bool readState(const void* src,size_t len,Bank& bank,Settings& settings) {
    if(!src || len>16000000) return false;
    Input in{static_cast<const uint8_t*>(src),len};
    Bank b; Settings s;
    try {
        if(in.get()!=0x014b5352) return false;
        for(int i=0;i<Count;++i) {
            s[i]=in.value();
            if(s[i]<ranges[i].lo-.001f || s[i]>ranges[i].hi+.001f) return false;
            s[i]=std::clamp(s[i],ranges[i].lo,ranges[i].hi);
        }
        auto count=in.get(); if(count>2) return false;
        if(count) {
            b.rate=int(in.get()); if(b.rate<8000 || b.rate>192000) return false;
            auto n=in.get(); if(n>1024 || n>in.left) return false;
            b.name.assign(reinterpret_cast<const char*>(in.p),n); in.left-=n; in.p+=n;
            for(unsigned i=0;i<count;++i) {
                Group g;
                g.repetitions=int(in.get()); auto m=in.get(), frames=in.get();
                if(g.repetitions<1 || g.repetitions>100000 || m<1 || m>5 ||
                   frames<2 || frames>unsigned(b.rate)*13/10 ||
                   4ull*frames*(m+1)>in.left) return false;
                auto readSignal=[&](Signal& signal) {
                    signal.resize(frames);
                    for(auto& x:signal) { x=in.value(); if(std::abs(x)>8) throw 1; }
                };
                readSignal(g.clean); g.takes.resize(m);
                for(auto& d:g.takes) readSignal(d);
                b.groups.push_back(std::move(g));
            }
        }
    } catch(...) { return false; }
    if(in.left) return false;
    settings=s; bank=std::move(b); return true;
}
Bytes wav24(const Clip& c) {
    if(!c.length()) return {};
    const auto data=uint32_t(c.length()*3), pad=data%2;
    Bytes b{'R','I','F','F'}; put(b,36+data+pad);
    b.insert(b.end(),{'W','A','V','E','f','m','t',' '});
    put(b,16); put(b,1,2); put(b,1,2); put(b,c.rate);
    put(b,3*c.rate); put(b,3,2); put(b,24,2);
    b.insert(b.end(),{'d','a','t','a'}); put(b,data);
    for(int i=0;i<c.length();++i) put(b,uint32_t(std::lround(c.sample(i)*8388607.f)),3);
    if(pad) b.push_back(0);
    return b;
}
}
