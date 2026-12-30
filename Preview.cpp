// Render exactly the same foreground geometry as the editor, to SVG for QA.
#include "Scene.h"
#include "Fixture.h"
#include <iostream>
using namespace rk;
struct Svg {
    std::string color(int c) {
        char s[12]; std::snprintf(s,sizeof(s),"#%06x",unsigned(c)); return s;
    }
    void line(float x,float y,float a,float b,int c,float w) {
        std::cout<<"<line x1='"<<x<<"' y1='"<<y<<"' x2='"<<a<<"' y2='"<<b<<"' stroke='"<<color(c)<<"' stroke-width='"<<w<<"' stroke-linecap='round'/>";
    }
    void dot(float x,float y,float r,int c,float a) {
        std::cout<<"<circle cx='"<<x<<"' cy='"<<y<<"' r='"<<r<<"' fill='"<<color(c)<<"' opacity='"<<a<<"'/>";
    }
    void box(ui::Box b,float r,int c,float a) {
        std::cout<<"<rect x='"<<b.x<<"' y='"<<b.y<<"' width='"<<b.w<<"' height='"<<b.h<<"' rx='"<<r<<"' fill='"<<color(c)<<"' opacity='"<<a<<"'/>";
    }
    void text(ui::Box b,const std::string& s,float h,int c,bool bold) {
        std::cout<<"<text x='"<<b.x+b.w/2<<"' y='"<<b.y+b.h/2+h*.34<<"' font-family='Liberation Sans' font-size='"<<h<<"' font-weight='"<<(bold?700:400)<<"' text-anchor='middle' fill='"<<color(c)<<"'>"<<s<<"</text>";
    }
};
int main() {
    auto b=analyse(fixture::testSignal(48000),48000);
    b.name="Prueba de bombo.wav";
    Settings p; p[FadeIn]=1.2f;p[FadeOut]=94;p[CurveOut]=1.75f;p[End]=95;
    ui::View v; v.update(&b,p);
    Svg pen;
    std::cout<<"<svg width='2160' height='940' viewBox='0 0 1080 470' xmlns='http://www.w3.org/2000/svg'>";
    ui::draw(pen,v,"",.52f,.286f,true);
    std::cout<<"</svg>";
}
