// Icône de PC FFT : même famille que les autres applis (œil en amande sur un
// carré arrondi sombre). Iris en dégradé violet -> vert, barres de spectre
// sobres dans la pupille. Écrit PCFFT.ico (make-icon.cmd).
#include <cmath>
#include <algorithm>
#include <fstream>
#include <vector>
#include <cstdint>
using namespace std;
struct Pixel{float r,g,b,a;};
static Pixel mix(Pixel a,Pixel b,float t){return {a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t,1};}
// Dégradé de la charte : violet -> vert.
static Pixel gradient(float t){
    const Pixel violet{.56f,.38f,.98f,1},green{.25f,.84f,.58f,1};
    return mix(violet,green,clamp(t,0.f,1.f));
}
Pixel shade(float x,float y,int size){
    // Fond : carré arrondi.
    float hw=.94f,r=.36f;
    float qx=max(abs(x)-(hw-r),0.f),qy=max(abs(y)-(hw-r),0.f);
    if(hypot(qx,qy)>r)return {};
    Pixel col{.13f,.13f,.13f,1};
    // Œil en amande : intersection de deux disques.
    float c=.4224f,rr=.9224f;
    float eye=max(hypot(x,y-c),hypot(x,y+c))-rr;
    float outline=size<=24?.10f:.07f;
    if(eye<outline)col={.04f,.04f,.04f,1};
    if(eye>=0)return col;
    col={.95f,.95f,.95f,1};                       // blanc de l'œil
    float d=hypot(x,y);
    float ring=size<=24?.07f:.04f;
    if(d<.46f+ring)col={.05f,.05f,.05f,1};       // bord de l'iris
    if(d<.46f){
        // Iris : dégradé diagonal violet (haut gauche) -> vert (bas droite), fibres discrètes.
        float t=.5f+.62f*(x+y)/.46f*.5f;
        float a=atan2(y,x);
        float fib=.93f+.04f*sin(a*29)+.03f*sin(a*13+1.3f);
        float k=(.72f+.28f*d/.46f)*fib;
        Pixel g=gradient(t);
        col={g.r*k,g.g*k,g.b*k,1};
    }
    float pupil=.31f;
    if(d<pupil){
        col={.02f,.02f,.02f,1};                  // pupille
        // Barres de spectre, arrondies, gris clair.
        static const float h3[]={.45f,.85f,.55f},h5[]={.40f,.70f,.95f,.60f,.35f},
            h7[]={.30f,.55f,.80f,1.0f,.65f,.75f,.35f};
        int n=size<=24?3:size<=48?5:7;
        const float* heights=n==3?h3:n==5?h5:h7;
        float span=.36f,pitch=span/n,w=pitch*(size<=24?.36f:.30f);
        float bars=1;
        for(int i=0;i<n;++i){
            float dx=x-(i-(n-1)*.5f)*pitch;
            float hh=heights[i]*.17f;
            bars=min(bars,hypot(dx,max(abs(y)-hh+w,0.f))-w);
        }
        if(bars<0)col={.86f,.92f,.92f,1};
    }
    // Reflet.
    if(hypot(x+.24f,y+.19f)<(size<=24?.07f:.055f))col={1,1,1,1};
    return col;
}
int main(){
    vector<int> sizes{16,20,24,32,40,48,64,96,128,256};
    ofstream out("PCFFT.ico",ios::binary);
    auto put=[&](uint32_t v,int n=4){out.write((char*)&v,n);};
    auto len=[](int s){return 4*s*s+4*((s+31)/32)*s;};
    put(65536);put((int)sizes.size(),2);
    int offset=6+16*(int)sizes.size();
    for(int s:sizes){
        put(s%256*257);put(1,2);put(32,2);put(40+len(s));put(offset);offset+=40+len(s);
    }
    for(int s:sizes){
        put(40);put(s);put(s*2);put(1,2);put(32,2);put(0);put(len(s));
        for(int i=0;i<4;i++)put(0);
        for(int y=s-1;y>=0;y--)for(int x=0;x<s;x++){
            Pixel v{};
            for(int j=0;j<4;j++)for(int i=0;i<4;i++){
                auto p=shade((x*4+i+.5f)/(2*s)-1,(y*4+j+.5f)/(2*s)-1,s);
                v.r+=p.r;v.g+=p.g;v.b+=p.b;v.a+=p.a;
            }
            for(float c:{v.b,v.g,v.r})put(uint32_t(min(1.f,c/max(v.a,1.f))*255+.5f),1);
            put(uint32_t(v.a*255/16+.5f),1);
        }
        for(int i=0;i<s*((s+31)/32);i++)put(0);
    }
    return !out;
}
