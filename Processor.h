#pragma once
#include "Engine.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <thread>

namespace rk {
Bank decode(const juce::File&, const Progress&);
class Processor final : public juce::AudioProcessor, private juce::AsyncUpdater {
public:
    Processor();
    ~Processor() override;
    const juce::String getName() const override { return "Resample Kicks"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    double getTailLengthSeconds() const override { return 1.3; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int,const juce::String&) override {}
    void prepareToPlay(double,int) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    using AudioProcessor::processBlock;
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;

    Settings settings() const;
    void put(int param,float value,bool gesture=true);
    void begin(int param) { parameters.at(size_t(param))->beginChangeGesture(); }
    void end(int param) { parameters.at(size_t(param))->endChangeGesture(); }
    std::shared_ptr<const Bank> bank() const {return storage.snapshot();}
    void load(const juce::File& file);
    void audition() { preview.store(true); }
    float takePeak() { return peak.exchange(0); }
    bool takeMidiLight() { return midiLamp.exchange(false); }
    float position() const {return cursor.load();}
    juce::String status() const;

private:
    std::array<juce::AudioParameterFloat*,Count> parameters {};
    Exchange storage;
    Voice voice;
    double hostRate=44100;
    std::atomic<bool> preview{false}, midiLamp{false}, resetVoice{false};
    std::atomic<float> cursor{-1},peak{0},progress{-1};
    std::atomic<unsigned> generation{0};
    std::thread worker;
    unsigned ticket=0;
    std::shared_ptr<const Bank> pending;
    juce::String problem, message;
    void handleAsyncUpdate() override;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Processor)
};
}
