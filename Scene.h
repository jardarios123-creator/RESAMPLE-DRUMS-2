#pragma once
#include "Engine.h"
#include <cstdio>

namespace rk::ui {
constexpr int width=1080,height=470;
struct Box {
    float x,y,w,h;
    bool has(float a,float b) const { return a>=x && b>=y && a<x+w && b<y+h; }
};
constexpr Box open{329,41,109,30},play{72,351,190,46},save{864,323,143,40},
              drag{864,382,143,42},screen{330,89,676,132},dry{798,239,99,28},
              clean{907,239,100,28},bankA{843,41,76,30},bankB{930,41,77,30};
inline Box takeBox(int i) {return {390.f+43*i,239,34,28};}
inline Box dial(int i) {return {344.f+128*i,332,88,106};}
constexpr int left=340, span=656;
struct View {
    int banks=0, takes=0, family=0, selected=0, count=0, rate=0;
    float x0=left, x1=left+span, fi=0, fo=0;
    Settings p;
    std::string name;
    std::array<float,span> top{},bottom{};
    void update(const Bank* b,const Settings& params) {
        *this=View{}; p=params;
        Clip c(b,p); if(!c.total) return;
        rate=b->rate; name=b->name; banks=int(b->groups.size());
        family=c.family;selected=c.take;
        takes=int(b->groups[c.family].takes.size());
        count=b->groups[c.family].repetitions;
        x0+=float(c.first)*span/c.total; x1=left+float(c.limit)*span/c.total;
        fi=c.in*span/c.total; fo=c.out*span/c.total;
        float peak=.02f;
        for(int i=0;i<span;++i) {
            const int start=i*c.total/span, end=std::max(start+1,(i+1)*c.total/span);
            float a=1.f,z=-1.f;
            for(int j=start;j<end;++j) {
                float x=c.sample(j-c.first);
                if(j<c.first || j>=c.limit) x=(*c.dry)[j]*(1-c.mix)+(*c.wet)[j]*c.mix;
                a=std::min(a,x);z=std::max(z,x);
            }
            top[i]=z;bottom[i]=a;
            if(left+i>=x0 && left+i<=x1) peak=std::max({peak,std::abs(a),std::abs(z)});
        }
        for(int i=0;i<span;++i) {
            top[i]=std::clamp(top[i]/peak,-1.f,1.f);
            bottom[i]=std::clamp(bottom[i]/peak,-1.f,1.f);
        }
    }
};
inline std::string oneDecimal(float n) {
    char txt[32]{}; std::snprintf(txt,sizeof(txt),"%.1f",double(n)); return txt;
}
inline float fraction(int i,float value) {
    const auto& r=ranges[i];
    float n=(value-r.lo)/(r.hi-r.lo);
    return i==FadeIn || i==FadeOut ? std::sqrt(n):n;
}
inline float realValue(int i,float n) {
    const auto& r=ranges[i];
    return r.lo+(r.hi-r.lo)*(i==FadeIn || i==FadeOut ? n*n:n);
}
inline float needle(float level) {
    const float db=20*std::log10(std::max(1.e-5f,level));
    constexpr float levels[]={-40,-20,-12,-9,-6,-4,-2,0,1,2,3};
    constexpr float angles[]={-34,-30,-22,-14,-6,0,6,13,19,25,30};
    if(db<=-40) return -34;
    for(int i=1;i<=10;++i) if(db<=levels[i])
        return angles[i-1]+(angles[i]-angles[i-1])*(db-levels[i-1])/(levels[i]-levels[i-1]);
    return 30;
}
constexpr int amber=0xffca73, bone=0xeee7d9, dim=0x898780, mint=0x85d2bc;
template<class Pen> void draw(Pen& g,const View& v,const std::string& status,float level,float cursor,bool midi) {
    auto selector=[&](Box box,const std::string& text,bool selected,bool enabled) {
        if(selected && enabled) {
            g.box(box,4,amber,.95f);
            g.line(box.x+3,box.y+1,box.x+box.w-3,box.y+1,0xffedbc,1.f);
        }
        g.text(box,text,13,enabled?(selected?0x292116:bone):dim,true);
    };
    selector(bankA,"KICK A",v.family==0,v.banks>0);
    selector(bankB,"KICK B",v.family==1,v.banks>1);
    for(int i=0;i<5;++i) selector(takeBox(i),std::to_string(i+1),v.selected==i,i<v.takes);
    selector(dry,"ORIGINAL",v.p[Blend]==0,v.banks>0);
    selector(clean,"AISLADO",v.p[Blend]>=99.99f,v.banks>0);
    const float rad=needle(level)*.01745329252f;
    g.line(167+79*std::tan(rad),164,167+151*std::sin(rad),243-151*std::cos(rad),0x342319,1.7f);
    if(midi) {
        g.dot(145,425,9,0xff3b11,.19f);g.dot(145,425,4,0xff4e23,1);g.dot(144,424,1.7f,0xffcf8c,1);
    }
    for(int i=0;i<4;++i) {
        const float angle=(fraction(i,v.p[i])-.5f)*4.712389f;
        float s=std::sin(angle),c=std::cos(angle),x=388.f+i*128;
        g.line(x+10*s,376-10*c,x+26*s,376-26*c,0x0e0d0b,5);
        g.line(x+10*s,376-10*c,x+26*s,376-26*c,bone,2.7f);
        auto text=i==Blend ? std::to_string(int(std::lround(v.p[i])))+" %" :
                  oneDecimal(v.p[i])+(i==Gain?" dB":" ms");
        g.text({x-34,415,68,21},text,13,amber,false);
    }
    if(!status.empty()) g.text({449,39,381,34},status,13,amber,true);
    else if(v.banks) {
        g.text({449,39,256,34},v.name,14,bone,true);
        g.text({707,39,122,34},oneDecimal(v.rate/1000.f)+" kHz",13,dim,false);
    } else g.text({449,39,381,34},"WAV    /    AIFF    /    FLAC    /    MP3",13,bone,false);
    if(!v.banks) {
        g.text({350,116,636,38},"Arrastra un loop, un golpe o una pista",21,amber,true);
        g.text({350,156,636,32},"O pulsa ABRIR para elegir un archivo",15,bone,false);
        return;
    }
    g.text({611,239,177,28},std::to_string(v.count)+(v.count==1?" golpe":" golpes"),13,bone,false);
    float prev=152;
    for(int i=0;i<span;++i) {
        float x=left+i+.5f;
        float a=152-v.top[i]*47,b=152-v.bottom[i]*47;
        auto col=x<v.x0 || x>v.x1?0x515856:0xffbd5c;
        g.line(x,std::min(a,prev)-.45f,x,std::max(b,prev)+.45f,col,1.05f);
        prev=(a+b)*.5f;
    }
    // Upper tabs trim. Lower square anchors adjust fade length and curvature.
    for(int j=0;j<2;++j) {
        float x=j?v.x1:v.x0,dx=j?-v.fo:v.fi,exp=j?v.p[CurveOut]:v.p[CurveIn];
        g.line(x,96,x,206,mint,1.4f);
        g.box({x-5,92,10,10},2,mint,1);
        float px=x,py=199;
        for(int i=1;i<=40;++i) {
            float t=i/40.f, xx=x+dx*t,yy=199-93*std::pow(t,exp);
            g.line(px,py,xx,yy,bone,1.25f);px=xx;py=yy;
        }
        g.line(x+dx,106,x+dx,209,0x776e5c,.7f);
        g.box({x+dx-5,205,10,10},2,bone,1);
    }
    if(cursor>=0) g.line(left+span*cursor,92,left+span*cursor,215,0xffffff,1.4f);
}
}
