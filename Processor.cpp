#include "Processor.h"
#include <stdexcept>
#include <cstring>

namespace rk {
Bank decode(const juce::File& f,const Progress& callback) {
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(f));
    if(!reader) throw std::runtime_error("Formato no reconocido. Prueba WAV.");
    if(reader->numChannels<1 || reader->numChannels>2)
        throw std::runtime_error("Usa una pista mono o estereo.");
    if(!std::isfinite(reader->sampleRate) || reader->sampleRate<8000 || reader->sampleRate>192000)
        throw std::runtime_error("Se admiten de 8 a 192 kHz.");
    if(reader->lengthInSamples<reader->sampleRate*.005 || reader->lengthInSamples>60000000)
        throw std::runtime_error("Usa un fragmento de 5 ms a 60 M de muestras.");
    const int rate=int(std::lround(reader->sampleRate)),n=int(reader->lengthInSamples);
    const int channels=int(reader->numChannels);
    constexpr int block=32768;
    Signal mono(size_t(n),0.f);
    juce::AudioBuffer<float> data(channels,block);
    for(int offset=0;offset<n;offset+=block) {
        if(callback && !callback(.22f*offset/n)) return {};
        int samples=std::min(n-offset,block);
        if(!reader->read(&data,0,samples,offset,true,true))
            throw std::runtime_error("Error al leer el audio.");
        for(int ch=0;ch<channels;++ch) {
            auto* x=data.getReadPointer(ch);
            for(int j=0;j<samples;++j) mono[size_t(offset+j)]+=x[j]/channels;
        }
    }
    auto result=analyse(std::move(mono),rate,[&](float x){return !callback || callback(.22f+.78f*x);});
    if(result.groups.empty()) throw std::runtime_error("No se detectaron golpes. Prueba otro audio.");
    result.name=f.getFileName().substring(0,180).toStdString();
    return result;
}

Processor::Processor() : AudioProcessor(BusesProperties().withOutput("Out",juce::AudioChannelSet::stereo(),true)) {
    for(int i=0;i<Count;++i) {
        const auto& r=ranges[i];
        auto* p=new juce::AudioParameterFloat(juce::ParameterID{r.id,1},r.name,
            juce::NormalisableRange<float>(r.lo,r.hi,r.step),r.initial);
        parameters[size_t(i)]=p;
        addParameter(p);
    }
}
Processor::~Processor() {
    ++generation;
    if(worker.joinable()) worker.join();
    cancelPendingUpdate();
}
void Processor::load(const juce::File& file) {
    // Called on the message thread. Completion is picked up on the same thread.
    if(worker.joinable()) return;
    ticket=++generation;
    progress.store(0);
    pending.reset(); problem.clear(); message.clear();
    try {
        worker=std::thread([this,file,serial=ticket]() {
            try {
                auto result=decode(file,[&](float v){
                    progress.store(v);
                    return generation.load()==serial;
                });
                if(!result.groups.empty()) pending=std::make_shared<Bank>(std::move(result));
            } catch(const std::exception& e) {
                problem=juce::String::fromUTF8(e.what());
            } catch(...) { problem="No se pudo analizar el audio."; }
            triggerAsyncUpdate();
        });
    } catch(...) { progress.store(-1); message="No se pudo iniciar el analisis."; }
}
void Processor::handleAsyncUpdate() {
    if(worker.joinable()) worker.join();
    progress.store(-1);
    if(ticket!=generation.load()) { pending.reset(); return; }
    if(!pending) { message=problem; return; }
    storage.publish(std::move(pending)); resetVoice.store(true);
    for(int param:{int(Start),int(End),int(Family),int(Take)}) put(param,ranges[param].initial);
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged(true));
}
juce::String Processor::status() const {
    const auto p=progress.load();
    return p<0 ? message : "Analizando   "+juce::String(int(p*100))+" %";
}
Settings Processor::settings() const {
    Settings p;
    for(int i=0;i<Count;++i) p[i]=parameters[size_t(i)]->get();
    return p;
}
void Processor::put(int param,float value,bool gesture) {
    auto* p=parameters.at(size_t(param));
    if(gesture) p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1(std::clamp(value,ranges[param].lo,ranges[param].hi)));
    if(gesture) p->endChangeGesture();
}
void Processor::getStateInformation(juce::MemoryBlock& dest) {
    const auto b=bank();
    auto state=saveState(b.get(),settings());
    dest.setSize(state.size());
    std::memcpy(dest.getData(),state.data(),state.size());
}
void Processor::setStateInformation(const void* data,int len) {
    Bank b; Settings s;
    if(len<=0 || !readState(data,size_t(len),b,s)) return;
    ++generation;
    for(int i=0;i<Count;++i) put(i,s[i],false);
    if(b.groups.empty()) storage.publish({});
    else storage.publish(std::make_shared<Bank>(std::move(b)));
    resetVoice.store(true);
}
bool Processor::isBusesLayoutSupported(const BusesLayout& layout) const {
    auto out=layout.getMainOutputChannelSet();
    return layout.inputBuses.isEmpty() && (out==juce::AudioChannelSet::mono() || out==juce::AudioChannelSet::stereo());
}
void Processor::prepareToPlay(double rate,int) {
    hostRate=rate; voice.reset(); peak.store(0); cursor.store(-1);
}
void Processor::releaseResources() { voice.reset(); cursor.store(-1); }
void Processor::processBlock(juce::AudioBuffer<float>& buffer,juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals quiet;
    buffer.clear();
    const Bank* b=storage.acquire();
    if(resetVoice.exchange(false)) voice.reset();
    const Clip c(b,settings());
    int pos=0;
    float meter=0;
    if(preview.exchange(false)) voice.trigger(1,c.rate,hostRate);
    const auto fill=[&](int until) {
        if(pos<until && buffer.getNumChannels()>0 && c.length()) {
            auto* l=buffer.getWritePointer(0);
            for(;pos<until;++pos) {
                const float s=voice.tick(c); l[pos]=s;
                meter=std::max(meter,std::abs(s));
            }
        } else pos=until;
    };
    const int count=buffer.getNumSamples();
    for(const auto meta:midi) {
        if(meta.numBytes<3) continue;
        const auto* bytes=meta.data;
        int kind=bytes[0]&0xf0;
        if(kind==0x90 && bytes[2]>0) {
            fill(std::clamp(meta.samplePosition,pos,count));
            voice.trigger(bytes[2]/127.f,c.rate,hostRate);
            midiLamp.store(true);
        } else if(kind==0xb0 && (bytes[1]==120 || bytes[1]==123)) {
            fill(std::clamp(meta.samplePosition,pos,count)); voice.reset();
        }
    }
    fill(count);
    if(buffer.getNumChannels()>1) buffer.copyFrom(1,0,buffer,0,0,count);
    midi.clear();
    cursor.store(voice.fraction(c));
    if(meter>peak.load()) peak.store(meter);
    storage.release();
}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {return new rk::Processor();}
