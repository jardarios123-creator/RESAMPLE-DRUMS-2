#include "Engine.h"
#include <complex>
#include <numeric>

namespace rk {
namespace {
constexpr float pi=3.14159265358979323846f;
inline float at(const Signal& x,int i) { return i>=0 && i<int(x.size()) ? x[size_t(i)] : 0.f; }
struct Hit { int pos; float score; };
struct Match { int id, pos; float similarity; };
struct Filter {
    double b0,b1,b2,a1,a2,z1=0,z2=0;
    Filter(double fc,int rate,bool low) {
        const double a=std::tan(pi*fc/rate), h=std::sqrt(2.)*a, n=1/(1+h+a*a);
        b0=b2=low?a*a*n:n; b1=low?2*b0:-2*b0;
        a1=2*(a*a-1)*n; a2=(1-h+a*a)*n;
    }
    float run(double x) {
        const double y=b0*x+z1; z1=b1*x-a1*y+z2; z2=b2*x-a2*y;
        return float(y);
    }
};
struct Stopped {};
struct Detector {
    const Signal& src;
    int fs,step,hop;
    const Progress& progress;
    Signal low;
    std::vector<Hit> hits;
    void report(float p) const { if(progress && !progress(p)) throw Stopped{}; }
    int ms(double t) const { return int(std::lround(t*fs*.001)); }
    // 2 ms frames. Score a growth in sub/low-mid energy against its local floor.
    void detect() {
        Filter hp(29,fs,false), lp(175,fs,true), roll(260,fs,true);
        const int n=int(src.size());
        Signal power, peak;
        float maxLow=0, maxInput=0;
        for(int k=0;k<n;k+=hop) {
            if(k%(hop*256)==0) report(.28f*k/n);
            float e=0, p=0;
            for(int i=k;i<std::min(k+hop,n);++i) {
                float y=roll.run(lp.run(hp.run(src[size_t(i)])));
                if(i%step==0) low.push_back(y);
                e+=y*y; p=std::max(p,std::abs(src[size_t(i)]));
            }
            power.push_back(e/hop); peak.push_back(p);
            maxLow=std::max(maxLow,power.back()); maxInput=std::max(maxInput,p);
        }
        if(maxInput<1e-6f) return;
        const int frames=int(power.size());
        std::vector<double> sum(power.size()+1,0);
        for(int i=0;i<frames;++i) sum[i+1]=sum[i]+power[i];
        auto mean=[&](int i,int j) {
            return float((sum[std::clamp(j,0,frames)]-sum[std::clamp(i,0,frames)])/(j-i));
        };
        std::vector<Hit> candidates;
        for(int i=0;i<frames;++i) {
            float pre=mean(i-22,i), body=mean(i,i+19), tail=mean(i+19,i+46);
            if(body<maxLow*.007f || body<pre*1.25f || body<1e-14f) continue;
            float novelty=(body-pre)/(body+pre+1e-12f);
            float rise=mean(i,i+6)/(body+1e-12f);
            float score=std::sqrt(body)*novelty*(.58f+.42f*std::min(rise,1.9f))
                        *(.78f+.22f*std::min(1.f,body/(tail+1e-12f)));
            candidates.push_back({i,score});
        }
        std::sort(candidates.begin(),candidates.end(),[](auto a,auto b){return a.score>b.score;});
        std::vector<bool> blocked(size_t(frames),false);
        for(auto c:candidates) {
            if(c.score<candidates.front().score*.09f || hits.size()>=256) break;
            const int i=c.pos;
            if(blocked[i]) continue;
            for(int j=std::max(0,i-57);j<=std::min(frames-1,i+57);++j) blocked[j]=true;
            // Snap to the first broadband rise around the delayed low-frequency onset.
            int k=std::max(0,i-2);
            float bestJump=0;
            for(int j=std::max(0,i-7);j<=std::min(frames-1,i+3);++j) {
                float jump=peak[j]-.5f*(at(peak,j-1)+at(peak,j-2));
                if(jump>bestJump) { bestJump=jump; k=j; }
            }
            int pos=k*hop;
            while(pos<std::min(n-1,(k+1)*hop) && std::abs(src[size_t(pos)])<peak[k]*.07f) ++pos;
            hits.push_back({pos,c.score});
        }
        if(hits.empty()) {
            int i=0;
            while(i<n-1 && std::abs(src[size_t(i)])<.02f*maxInput) ++i;
            hits.push_back({i,1});
        }
        std::sort(hits.begin(),hits.end(),[](auto a,auto b){return a.pos<b.pos;});
        // A sustained bass can beat against the dying kick. Reject weak
        // rebounds in that tail without imposing a longer blanket dead time.
        size_t kept=0;
        for(const auto& h:hits) {
            if(kept && h.pos-hits[kept-1].pos<ms(225) &&
               h.score<.33f*hits[kept-1].score) continue;
            hits[kept++]=h;
        }
        hits.resize(kept);
    }
    // Coarse normalized cross-correlation at ~4 kHz. Positives only, to avoid
    // adding phase-inverted bass cycles. Penalise alignments far from the attack.
    Match compare(int ref,int id) const {
        const int a=hits[ref].pos/step, b=hits[id].pos/step;
        Match best{id,hits[id].pos,0};
        for(int d=-ms(12)/step;d<=ms(12)/step;++d) {
            double aa=1e-14,bb=1e-14,ab=0;
            for(int i=0;i<ms(116)/step;i+=3) {
                const float x=at(low,a+i),y=at(low,b+i+d);
                aa+=x*x; bb+=y*y; ab+=x*y;
            }
            const float r=float(ab/std::sqrt(aa*bb))-.06f*float(std::abs(d)*step)/ms(12);
            if(r>best.similarity) best={id,hits[ref].pos+(b+d-a)*step,r};
        }
        return best;
    }
    void align(int ref,Match& m) const {
        if(ref==m.id) { m.pos=hits[ref].pos; return; }
        const int start=hits[ref].pos, center=m.pos;
        double best=-2;
        for(int shift=-step*2;shift<=step*2;++shift) {
            double aa=1e-14,bb=1e-14,ab=0;
            for(int i=-ms(2);i<ms(50);i+=std::max(1,fs/48000)) {
                float x=at(src,start+i), y=at(src,center+i+shift);
                aa+=x*x; bb+=y*y; ab+=x*y;
            }
            double score=ab/std::sqrt(aa*bb);
            if(score>best) { best=score; m.pos=center+shift; }
        }
    }
    std::vector<Match> cluster(std::vector<int>& ids,int family) const {
        // Try several high-energy templates, spaced across the ranked list.
        double best=-1;
        std::vector<Match> chosen;
        int ref=0;
        const int tries=std::min(12,int(ids.size()));
        for(int k=0;k<tries;++k) {
            report(.29f+.34f*family+.11f*k/tries);
            const int seed=ids[k<6?k:int(ids.size()*(k-5)/8)];
            double score=0; std::vector<Match> near;
            for(auto id:ids) {
                Match m=compare(seed,id);
                if(id==seed) m={id,hits[id].pos,1};
                if(m.similarity>=.70f) {
                    near.push_back(m); score+=m.similarity*m.similarity*hits[id].score;
                }
            }
            if(score>best) { best=score; chosen=std::move(near); ref=seed; }
        }
        std::sort(chosen.begin(),chosen.end(),[&](auto a,auto b){
            if(a.id==ref || b.id==ref) return a.id==ref && b.id!=ref;
            return a.similarity*hits[a.id].score>b.similarity*hits[b.id].score;
        });
        ids.erase(std::remove_if(ids.begin(),ids.end(),[&](int id) {
            return compare(ref,id).similarity>=.56f || id==ref;
        }),ids.end());
        for(size_t i=0;i<std::min<size_t>(chosen.size(),24);++i) align(ref,chosen[i]);
        return chosen;
    }
};

using C=std::complex<float>;
using Spectrum=std::vector<C>;
void fft(Spectrum& a,bool inverse) {
    const int n=int(a.size());
    for(int i=1,j=0;i<n;++i) {
        int bit=n>>1;
        while(j&bit) { j^=bit; bit>>=1; }
        j^=bit;
        if(i<j) std::swap(a[i],a[j]);
    }
    for(int len=2;len<=n;len<<=1) {
        const float phi=(inverse?2:-2)*pi/len;
        C w(std::cos(phi),std::sin(phi));
        for(int k=0;k<n;k+=len) {
            C r(1,0);
            for(int j=0;j<len/2;++j,r*=w) {
                C x=a[k+j],y=a[k+j+len/2]*r;
                a[k+j]=x+y; a[k+j+len/2]=x-y;
            }
        }
    }
    if(inverse) for(auto& x:a) x/=float(n);
}

// Square-root Hann analysis/synthesis. Attenuate incoherent bins and cap the
// influence of outliers relative to the median. A one-hit file falls back to
// gentle spectral subtraction of the audio immediately before the transient.
Group isolate(const Detector& d,const std::vector<Match>& matches,int family) {
    Group g;
    g.repetitions=int(matches.size());
    const int m=std::min(24,g.repetitions);
    const int lead=d.ms(3);
    int length=d.ms(1000);
    std::vector<int> gaps;
    for(int h=0;h<m;++h) {
        const int next=matches[h].id+1;
        if(next<int(d.hits.size())) gaps.push_back(d.hits[next].pos-matches[h].pos-d.ms(3));
    }
    if(!gaps.empty()) {
        std::sort(gaps.begin(),gaps.end());
        length=std::clamp(gaps[gaps.size()/5],d.ms(90),length);
    }
    length=std::min(length,int(d.src.size())-matches.front().pos+lead);
    length=std::max(length,d.ms(5));
    int n=512;
    while(n<d.ms(18) && n<4096) n*=2;
    const int hop=n/4;
    Signal window(n), norm(length,0), gain(m,1.f);
    for(int i=0;i<n;++i) window[i]=std::sin(pi*(i+.5f)/n);
    g.clean.assign(length,0);
    float ref=1;
    for(int h=0;h<m;++h) {
        float e=1e-12f;
        for(int i=0;i<d.ms(74);++i) {
            float s=at(d.src,matches[h].pos+i); e+=s*s;
        }
        if(!h) ref=e;
        gain[h]=std::clamp(std::sqrt(ref/e),.45f,2.2f);
        if(h<5) {
            Signal x(length);
            for(int i=0;i<length;++i) x[i]=at(d.src,matches[h].pos-lead+i);
            g.takes.push_back(std::move(x));
        }
    }
    std::vector<Spectrum> specs(size_t(m),Spectrum(n,C{}));
    Spectrum out(n), noise(n);
    for(int j=0;j<n;++j) noise[j]=at(d.src,matches[0].pos-lead-n+j)*window[j];
    fft(noise,false);
    for(int start=-n+hop;start<length;start+=hop) {
        d.report(.41f+.34f*family+.20f*float(start+n)/(length+n));
        for(int h=0;h<m;++h) {
            auto& x=specs[h];
            for(int i=0;i<n;++i) x[i]=at(d.src,matches[h].pos-lead+start+i)*window[i]*gain[h];
            fft(x,false);
        }
        for(int j=0;j<=n/2;++j) {
            C v{};
            if(m==1) {
                auto x=specs[0][j];
                float suppression=1-.70f*std::norm(noise[j])/(std::norm(x)+1e-14f);
                v=x*std::clamp(suppression,.24f,1.f);
            } else {
                std::array<float,24> mags{};
                for(int h=0;h<m;++h) mags[h]=std::abs(specs[h][j]);
                std::nth_element(mags.begin(),mags.begin()+m/2,mags.begin()+m);
                float ceiling=1.5f*mags[m/2]+1e-10f, sum=0;
                for(int h=0;h<m;++h) {
                    C z=specs[h][j];
                    float a=std::abs(z), w=std::min(1.f,ceiling/(a+1e-14f));
                    v+=z*w; sum+=a*w;
                }
                const float coherence=std::min(1.f,std::abs(v)/(sum+1e-13f));
                const bool attack=start+n/2<lead+d.ms(16);
                const float floor=attack?.54f:.12f;
                v*= (floor+(1-floor)*coherence*coherence)/m;
            }
            out[j]=v;
            if(j>0 && j<n/2) out[n-j]=std::conj(v);
        }
        fft(out,true);
        for(int i=0;i<n;++i) {
            int k=i+start;
            if(k>=0 && k<length) {
                g.clean[k]+=out[i].real()*window[i];
                norm[k]+=window[i]*window[i];
            }
        }
    }
    float peak=0;
    for(int i=0;i<length;++i) {
        g.clean[i]/=std::max(norm[i],1e-9f);
        peak=std::max(peak,std::abs(g.clean[i]));
    }
    if(peak>1.f) for(auto& x:g.clean) x/=peak;
    int last=length-1;
    while(last>0 && std::abs(g.clean[last])<peak*.005f) --last;
    const int end=std::min(length,std::max(d.ms(60),last+d.ms(38)));
    g.clean.resize(end);
    for(auto& x:g.takes) x.resize(end);
    return g;
}
}
Bank analyse(Signal audio,int rate,const Progress& proceed) {
    if(rate<8000 || rate>192000 || audio.size()<size_t(rate/200) || audio.size()>60000000) return {};
    for(auto& x:audio) x=std::isfinite(x)?std::clamp(x,-4.f,4.f):0;
    try {
        Detector d{audio,rate,std::max(1,rate/4000),std::max(1,rate/500),proceed,{},{}};
        d.detect();
        if(d.hits.empty()) return {};
        std::vector<int> ids(d.hits.size()); std::iota(ids.begin(),ids.end(),0);
        std::sort(ids.begin(),ids.end(),[&](int a,int b){return d.hits[a].score>d.hits[b].score;});
        Bank b; b.rate=rate;
        for(int k=0;k<2 && !ids.empty();++k) {
            auto selection=d.cluster(ids,k);
            if(selection.empty() || (k && selection.size()<2)) break;
            b.groups.push_back(isolate(d,selection,k));
        }
        d.report(1.f);
        return b;
    } catch(const Stopped&) { return {}; }
}
}
