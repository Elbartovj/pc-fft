#include <cmath>
#include <algorithm>
#include <fstream>
#include <vector>
#include <cstdint>
using namespace std;
struct Pixel{float r,g,b,a;};
Pixel shade(float x,float y,int size){
    float edge=hypot(max(abs(x)-.59f,0.f),max(abs(y)-.59f,0.f))-.38f;
    if(edge>0)return {};
    float eye=abs(hypot(x,abs(y)+.42f)-1.0f),iris=abs(hypot(x,y)-.448f);
    float width=size<=24?.052f:.039f;
    float rim=abs(edge+.015f)-(size<=24?.015f:.006f);
    float outline=min({eye-width,iris-width*.88f,rim});
    float h3[]={.1f,.27f,.15f},h5[]={.075f,.17f,.29f,.115f,.07f},h7[]={.06f,.125f,.218f,.294f,.141f,.192f,.075f};
    int n=size<=24?3:size<=40?5:7;
    auto heights=n==3?h3:n==5?h5:h7;
    float pitch=.66f/n,bars=1,r=pitch*.295f;
    for(int i=0;i<n;++i){
        float dx=x-(i-(n-1)*.5f)*pitch;
        bars=min(bars,hypot(dx,max(abs(y)-heights[i]+r,0.f))-r);
    }
    auto glow=[](float d,float s){float q=max(d,0.f)/s;return exp(-q*q);};
    float light=glow(outline,.017f)*.63f+glow(outline,.064f)*.28f+glow(outline,.15f)*.11f
               +glow(bars,.009f)*.88f+glow(bars,.042f)*.25f;
    float core=glow(outline+.02f,.017f)*.22f+glow(bars+.01f,.012f)*.35f;
    float t=clamp(.54f+.54f*x+.31f*y,0.f,1.f);
    float hot=clamp((t-.52f)*2.1f,0.f,1.f);
    float red=min(1.f,.39f+1.55f*t), green=.19f+.62f*hot, blue=1.f-.88f*hot;
    float inner=glow(bars,.038f);
    green+=inner*(.29f+.3f*x);
    red+=inner*.4f;
    blue-=inner*.26f;
    float aura=glow(outline,.26f);
    return {.037f+core+red*light+.045f*aura,.019f+core+green*light,.084f+core+blue*light+.054f*aura,1};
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


