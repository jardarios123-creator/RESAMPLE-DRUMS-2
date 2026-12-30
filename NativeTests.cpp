#include "Processor.h"
#include "Fixture.h"
#include <iostream>
#include <stdexcept>
#define VERIFY_RK(expr) do {if(!(expr)) throw std::runtime_error(#expr);} while(false)

int main(int argc,char** argv) try {
    juce::ScopedJuceInitialiser_GUI initialiser;
    VERIFY_RK(argc==2);
    // Exercise the actual JUCE WAV decoder on an independent, local test file.
    auto b=rk::analyse(fixture::testSignal(48000),48000);
    auto bytes=rk::wav24(rk::Clip(&b,{}));
    juce::TemporaryFile tmp(".wav");
    VERIFY_RK(tmp.getFile().replaceWithData(bytes.data(),bytes.size()));
    auto decoded=rk::decode(tmp.getFile(),{});
    VERIFY_RK(decoded.rate==48000 && !decoded.groups.empty());

    // Functional integration, including sample-accurate MIDI and project recall.
    auto data=rk::saveState(&b,{});
    rk::Processor processor;
    processor.setStateInformation(data.data(),int(data.size()));
    VERIFY_RK(processor.bank()!=nullptr);
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    rk::Processor recalled;
    recalled.setStateInformation(state.getData(),int(state.getSize()));
    VERIFY_RK(recalled.bank()!=nullptr);
    for(double rate:{44100.,48000.,96000.}) {
        for(int frames:{64,257,1024}) {
            recalled.prepareToPlay(rate,frames);
            juce::AudioBuffer<float> audio(2,frames);
            juce::MidiBuffer events;
            events.addEvent(juce::MidiMessage::noteOn(1,60,1.f),13);
            float maxPeak=0;
            for(int block=0;block<30;++block) {
                recalled.processBlock(audio,events);
                if(!block) VERIFY_RK(audio.getMagnitude(0,0,13)==0);
                for(int i=0;i<frames;++i) {
                    const auto x=audio.getSample(0,i);
                    VERIFY_RK(std::isfinite(x) && x==audio.getSample(1,i));
                    maxPeak=std::max(maxPeak,std::abs(x));
                }
            }
            VERIFY_RK(maxPeak>.01f);
            recalled.releaseResources();
        }
    }
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(recalled.createEditor());
        VERIFY_RK(editor && editor->getWidth()>700);
        auto panel=editor->createComponentSnapshot(editor->getLocalBounds());
        VERIFY_RK(panel.isValid() && panel.getPixelAt(110,125).getRed()>90);
    }
    // Load the delivered module through the host API, separate from the class test.
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> entries;
    format.findAllTypesForFile(entries,juce::String::fromUTF8(argv[1]));
    VERIFY_RK(entries.size()>0 && entries[0]->isInstrument);
    juce::String problem;
    auto instance=format.createInstanceFromDescription(*entries[0],48000.,512,problem);
    if(!instance) throw std::runtime_error(problem.toStdString());
    VERIFY_RK(instance->hasEditor() && instance->getTotalNumOutputChannels()>=1);
    instance->prepareToPlay(48000.,512);
    juce::MidiBuffer events;
    juce::AudioBuffer<float> audio(2,512); audio.clear();
    events.addEvent(juce::MidiMessage::noteOn(1,60,1.f),0);
    instance->processBlock(audio,events);
    VERIFY_RK(audio.getMagnitude(0,512)<.00001f);
    instance->releaseResources();
    std::cout<<"Decoder, editor, MIDI, recall, VST3 scan, instantiation and silent block OK.\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"RKProbe: "<<e.what()<<"\n"; return 1;
}
