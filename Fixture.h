#pragma once
#include "Engine.h"
#include <random>
namespace fixture {
// Unpitched test transients, with a swept low resonance and an independent
// interferer at each onset. No recordings or external assets are used.
inline float pulse(double t,int type=0) {
    if(t<0 || t>=.37) return 0;
    constexpr double tau=6.283185307179586;
    double f=type?91:54, sweep=type?1.1:2.75;
    return float(.69*std::sin(tau*(f*t+sweep*(1-std::exp(-t/.019))))*std::exp(-t*14.5)
          +.14*std::sin(tau*2600*t)*std::exp(-t*750));
}
inline rk::Signal testSignal(int rate,int count=12,bool second=false,double noise=.08) {
    rk::Signal x(size_t((.1+count*.437)*rate));
    std::mt19937 gen(333);
    std::normal_distribution<float> dist(0.f,float(noise));
    for(auto& v:x) v=dist(gen);
    for(int h=0;h<count;++h) {
        int at=int((.05+h*.437)*rate)+(h*73)%99;
        for(int i=0;i<int(.37*rate);++i)
            x[size_t(at+i)]+=pulse(double(i)/rate,second && h>=count/2);
    }
    return x;
}
}
