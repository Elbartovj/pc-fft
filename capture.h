#pragma once
#include <array>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <complex>
#include <algorithm>
#include <cmath>

struct Spectrum {
    std::array<float,64> bands{};
    float peak(float low, float high) const {
        int a=int(63*std::min(low,high)), b=int(63*std::max(low,high));
        return *std::max_element(bands.begin()+a,bands.begin()+b+1);
    }
};
struct Analyzer {
    static constexpr int N=2048;
    static constexpr float tau=6.28318530718f;
    float samples[N]{},window[N];
    std::complex<float> roots[N/2];
    int pos=0;
    Analyzer(){
        for(int i=0;i<N;i++) window[i]=.5f-.5f*cosf(tau*i/N);
        for(int i=0;i<N/2;i++) roots[i]=std::polar(1.f,-tau*i/N);
    }
    void push(float v){samples[pos]=v;pos=(pos+1)%N;}
    Spectrum analyze(float rate){
        std::complex<float> x[N];
        for(int i=0,j=0;i<N;i++){
            x[j]=samples[(pos+i)%N]*window[i];
            int bit=N/2;
            while(bit && (j&bit)){j^=bit;bit>>=1;}
            j|=bit;
        }
        for(int len=2;len<=N;len*=2)
            for(int i=0;i<N;i+=len)
                for(int j=0;j<len/2;j++){
                    auto a=x[i+j], b=x[i+j+len/2]*roots[j*N/len];
                    x[i+j]=a+b;
                    x[i+j+len/2]=a-b;
                }
        Spectrum s;
        for(int k=1;k<N/2;k++){
            float hz=k*rate/N;
            if(hz>20000)break;
            int bin=std::clamp(int(64*log10f(hz/20)/3),0,63);
            s.bands[bin]=std::max(s.bands[bin],std::abs(x[k])*4/N);
        }
        return s;
    }
};

