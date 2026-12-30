#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace rk {
using Signal = std::vector<float>;
struct Group {
    int repetitions = 0;
    Signal clean;
    std::vector<Signal> takes;
};
struct Bank {
    int rate = 0;
    std::string name;
    std::vector<Group> groups;
};
// Input samples are mono at the given native rate. Cancellation returns an empty bank.
using Progress = std::function<bool(float)>;
Bank analyse(Signal audio, int rate, const Progress& proceed = {});

enum Param { Blend, FadeIn, FadeOut, Gain, Start, End, CurveIn, CurveOut, Family, Take, Count };
struct Range { const char* id; const char* name; float lo, hi, step, initial; };
inline constexpr Range ranges[] = {
    {"blend", "Isolation (%)", 0, 100, .1f, 100},
    {"inMs", "Fade in (ms)", 0, 200, .1f, .3f},
    {"outMs", "Fade out (ms)", 0, 700, .1f, 35},
    {"db", "Output (dB)", -36, 6, .1f, -3},
    {"start", "Start (%)", 0, 99, .01f, 0},
    {"end", "End (%)", 1, 100, .01f, 100},
    {"inShape", "Fade in curve", .2f, 4, .01f, 1},
    {"outShape", "Fade out curve", .2f, 4, .01f, 1},
    {"group", "Kick bank", 1, 2, 1, 1},
    {"take", "Take", 1, 5, 1, 1}
};
static_assert(sizeof(ranges)/sizeof(Range)==Count, "Parameter mismatch");
struct Settings {
    std::array<float, Count> v {};
    Settings() { for(int i=0;i<Count;++i) v[i]=ranges[i].initial; }
    float& operator[](int i) { return v[i]; }
    float operator[](int i) const { return v[i]; }
};
struct Clip {
    const Signal *dry = nullptr, *wet = nullptr;
    int rate=0, family=0, take=0, first=0, limit=0, total=0;
    float mix=0, gain=1, in=0, out=0, ci=1, co=1;
    Clip()=default;
    Clip(const Bank* bank, const Settings& p);
    int length() const { return limit-first; }
    float sample(int index) const;
    Signal render() const;
};
// One audio reader, any number of non-realtime publishers. Ownership is always
// reclaimed by the publishing thread, never by processBlock.
class Exchange {
    mutable std::mutex lock;
    std::shared_ptr<const Bank> bank, retired;
    std::atomic<const Bank*> visible {nullptr}, reading {nullptr};
public:
    void publish(std::shared_ptr<const Bank> next);
    std::shared_ptr<const Bank> snapshot() const;
    const Bank* acquire();
    void release() { reading.store(nullptr); }
};
class Voice {
    double pos = -1, stride = 1;
    float velocity=1, previous=0, residual=0;
    int ramp=0, rampLength=1;
public:
    void reset() { *this=Voice{}; }
    void trigger(float strength, int sourceRate, double hostRate);
    float tick(const Clip& clip);
    float fraction(const Clip& c) const { return pos<0 || !c.total ? -1.f : float((c.first+pos)/c.total); }
};
using Bytes=std::vector<uint8_t>;
Bytes saveState(const Bank* bank, const Settings& settings);
bool readState(const void* source, size_t size, Bank& bank, Settings& settings);
Bytes wav24(const Clip& clip);
}
