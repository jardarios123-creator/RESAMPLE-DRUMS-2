#include "Processor.h"
#include "Scene.h"
#include <BinaryData.h>

namespace rk {
namespace {
struct Pen {
    juce::Graphics& g;
    void colour(int rgb,float alpha=1) {
        g.setColour(juce::Colour(0xff000000u|unsigned(rgb)).withAlpha(alpha));
    }
    void line(float x,float y,float u,float v,int c,float thick) {
        colour(c);
        g.drawLine(x,y,u,v,thick);
    }
    void dot(float x,float y,float r,int c,float alpha) {
        colour(c,alpha); g.fillEllipse(x-r,y-r,2*r,2*r);
    }
    void box(ui::Box b,float r,int c,float alpha) {
        colour(c,alpha); g.fillRoundedRectangle(b.x,b.y,b.w,b.h,r);
    }
    void text(ui::Box b,const std::string& str,float size,int c,bool bold) {
        colour(c);
        g.setFont(juce::Font(juce::FontOptions(size*1.13f,bold?juce::Font::bold:juce::Font::plain)));
        g.drawFittedText(juce::String::fromUTF8(str.c_str()),int(b.x),int(b.y),int(b.w),int(b.h),
                         juce::Justification::centred,1,.83f);
    }
};
constexpr const char* formats="*.wav;*.aif;*.aiff;*.flac;*.mp3";

class Editor final : public juce::AudioProcessorEditor, private juce::Timer,
                     public juce::FileDragAndDropTarget {
public:
    explicit Editor(Processor& source) : AudioProcessorEditor(&source),proc(source),
        panel(juce::ImageCache::getFromMemory(BinaryData::Panel_png,BinaryData::Panel_pngSize)) {
        setOpaque(true);
        setResizable(true,true);
        setResizeLimits(810,353,1620,705);
        if(auto* bounds=getConstrainer()) bounds->setFixedAspectRatio(double(ui::width)/ui::height);
        setSize(ui::width,ui::height);
        sync();
        startTimerHz(30);
    }
    ~Editor() override { stopTimer(); finishEdit(); }
    void paint(juce::Graphics& g) override {
        g.fillAll(juce::Colours::black);
        g.addTransform(juce::AffineTransform::scale(getWidth()/float(ui::width),getHeight()/float(ui::height)));
        g.drawImage(panel,juce::Rectangle<float>(0,0,float(ui::width),float(ui::height)),
                    juce::RectanglePlacement::stretchToFit);
        Pen pen{g};
        ui::draw(pen,view,caption,level,pos,lamp>0);
    }
    bool isInterestedInFileDrag(const juce::StringArray& files) override {
        if(files.isEmpty()) return false;
        auto ext=juce::File(files[0]).getFileExtension().toLowerCase();
        return ext==".wav" || ext==".aif" || ext==".aiff" || ext==".flac" || ext==".mp3";
    }
    void filesDropped(const juce::StringArray& files,int,int) override {
        if(!files.isEmpty()) start(juce::File(files[0]));
    }
    void mouseDown(const juce::MouseEvent& e) override {
        finishEdit();
        const auto x=logicalX(e),y=logicalY(e);
        if(ui::open.has(x,y) || (!current && ui::screen.has(x,y))) { choose(false); return; }
        for(int i=0;i<4;++i) if(ui::dial(i).has(x,y)) {
            if(e.getNumberOfClicks()>1) {proc.put(i,ranges[i].initial);return;}
            beginEdit(i,e);return;
        }
        if(!current) { notify("Abre un archivo de audio primero."); return; }
        if(ui::play.has(x,y)) {proc.audition();return;}
        if(ui::save.has(x,y)) {choose(true);return;}
        if(ui::drag.has(x,y)) {exportArmed=true;return;}
        if(ui::bankA.has(x,y) || ui::bankB.has(x,y)) {
            const int index=ui::bankA.has(x,y)?1:2;
            if(index>view.banks) {notify("No se detecto un segundo bombo.");return;}
            proc.put(Family,float(index));proc.put(Take,1);proc.audition();return;
        }
        for(int i=0;i<view.takes;++i) if(ui::takeBox(i).has(x,y)) {
            proc.put(Take,float(i+1));
            if(view.p[Blend]>=99.99f) proc.put(Blend,0);
            proc.audition();return;
        }
        if(ui::dry.has(x,y) || ui::clean.has(x,y)) {
            proc.put(Blend,ui::dry.has(x,y)?0.f:100.f); proc.audition();return;
        }
        if(ui::screen.has(x,y)) {
            if(e.getNumberOfClicks()>1) {
                for(int id:{Start,End,FadeIn,FadeOut,CurveIn,CurveOut}) proc.put(id,ranges[id].initial);
                return;
            }
            if(y>=193) {
                auto a=std::abs(x-view.x0-view.fi), b=std::abs(x-view.x1+view.fo);
                if(std::min(a,b)<16) {beginEdit(a<=b?FadeIn:FadeOut,e,true);return;}
            }
            const auto da=std::abs(x-view.x0), db=std::abs(x-view.x1);
            if(std::min(da,db)<17 || y<110) {beginEdit(da<=db?Start:End,e);return;}
            proc.audition();
        }
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if(exportArmed && e.getDistanceFromDragStart()>=5) {
            exportArmed=false; dragExport(); return;
        }
        if(edit<0) return;
        const float dx=logicalX(e)-startX,dy=startY-logicalY(e);
        if(edit==Start || edit==End) {
            const float lo=(edit==Start?0.f:initial[Start]+1.f);
            const float hi=(edit==Start?initial[End]-1.f:100.f);
            proc.put(edit,std::clamp(initial[edit]+dx*100.f/ui::span,lo,hi),false);
        } else if(shape>=0) {
            const Clip c(current.get(),initial);
            if(!c.rate || !c.total) return;
            const float ms=1000.f*c.total/c.rate;
            float base=(edit==FadeIn?c.in:c.out)*1000/c.rate;
            float length=base+(edit==FadeIn?dx:-dx)*ms/ui::span;
            proc.put(edit,std::clamp(length,0.f,1000.f*c.length()/c.rate),false);
            proc.put(shape,initial[shape]*std::exp(dy*.018f),false);
            notify(juce::String(proc.settings()[edit],1)+" ms   /   Curva "+juce::String(proc.settings()[shape],2));
        } else {
            float f=ui::fraction(edit,initial[edit])+(dy+.32f*dx)/(fine?950.f:155.f);
            proc.put(edit,ui::realValue(edit,std::clamp(f,0.f,1.f)),false);
        }
        sync();
    }
    void mouseUp(const juce::MouseEvent&) override { finishEdit(); }
private:
    Processor& proc;
    juce::Image panel;
    ui::View view;
    std::shared_ptr<const Bank> current;
    std::unique_ptr<juce::FileChooser> chooser;
    Settings initial;
    int edit=-1,shape=-1,lamp=0,noticeTicks=0;
    float startX=0,startY=0,level=0,pos=-1;
    bool exportArmed=false,fine=false;
    std::string caption;
    juce::String notice;
    float logicalX(const juce::MouseEvent& e) const {return e.position.x*ui::width/getWidth();}
    float logicalY(const juce::MouseEvent& e) const {return e.position.y*ui::height/getHeight();}
    void beginEdit(int id,const juce::MouseEvent& e,bool fade=false) {
        edit=id; initial=proc.settings(); fine=e.mods.isShiftDown();
        startX=logicalX(e);startY=logicalY(e);
        proc.begin(id);
        if(fade) {shape=id==FadeIn?CurveIn:CurveOut;proc.begin(shape);}
    }
    void finishEdit() {
        if(edit>=0) proc.end(edit);
        if(shape>=0) proc.end(shape);
        edit=shape=-1;exportArmed=false;
    }
    void notify(const juce::String& text) { notice=text;noticeTicks=82; }
    void start(const juce::File& file) {noticeTicks=0;proc.load(file);}
    void sync() {
        auto b=proc.bank();
        auto p=proc.settings();
        if(b!=current || p.v!=view.p.v) {
            current=std::move(b);view.update(current.get(),p);repaint();
        }
    }
    void timerCallback() override {
        sync();
        auto oldLevel=level, oldPos=pos;
        auto oldLamp=lamp;
        level=std::max(proc.takePeak(),level*.82f); if(level<.0001f) level=0;
        pos=proc.position();
        lamp=proc.takeMidiLight()?6:std::max(0,lamp-1);
        auto s=(noticeTicks>0?notice:proc.status()).toStdString();
        if(noticeTicks>0) --noticeTicks;
        if(oldLevel!=level || oldPos!=pos || oldLamp!=lamp || caption!=s) {
            caption=std::move(s);repaint();
        }
    }
    juce::String baseName() const {
        return juce::String("RK_")+(view.family==0?"A":"B")+"_T"+juce::String(view.selected+1);
    }
    void choose(bool writing) {
        auto path=juce::File::getSpecialLocation(juce::File::userMusicDirectory);
        if(writing) path=path.getNonexistentChildFile(baseName(),".wav",true);
        const auto flags=juce::FileBrowserComponent::canSelectFiles |
             (writing ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                      : juce::FileBrowserComponent::openMode);
        chooser=std::make_unique<juce::FileChooser>(writing?"Guardar bombo WAV":"Abrir audio",path,
                                                    writing?"*.wav":formats,true);
        auto safe=juce::Component::SafePointer<Editor>(this);
        auto bytes=writing?wav24(Clip(current.get(),proc.settings())):Bytes{};
        chooser->launchAsync(flags,[safe,writing,bytes=std::move(bytes)](const juce::FileChooser& fc) {
            if(safe==nullptr) return;
            auto f=fc.getResult();
            if(f==juce::File{}) return;
            if(!writing) {safe->start(f);return;}
            if(!f.hasFileExtension("wav")) {
                f=f.withFileExtension("wav");
                if(f.exists()) {safe->notify("El WAV ya existe. Elige otro nombre.");return;}
            }
            if(!bytes.empty() && f.replaceWithData(bytes.data(),bytes.size())) safe->notify("WAV guardado a 24 bits.");
            else safe->notify("Error al guardar el archivo.");
        });
    }
    void dragExport() {
        auto audio=wav24(Clip(current.get(),proc.settings()));
        auto dir=juce::File::getSpecialLocation(juce::File::userMusicDirectory)
                     .getChildFile("Resample Kicks").getChildFile("Exports");
        if(audio.empty() || dir.createDirectory().failed()) {notify("Usa GUARDAR WAV para elegir una carpeta.");return;}
        auto file=dir.getNonexistentChildFile(baseName(),".wav",true);
        if(!file.replaceWithData(audio.data(),audio.size())) {notify("No se pudo escribir el WAV.");return;}
        juce::StringArray files; files.add(file.getFullPathName());
        if(!juce::DragAndDropContainer::performExternalDragDropOfFiles(files,false,this))
            notify("WAV en Musica / Resample Kicks / Exports");
    }
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Editor)
};
}
juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}
