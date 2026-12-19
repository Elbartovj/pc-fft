#include <windows.h>
#include <objbase.h>
#include "pcasio.h"
#include <atomic>
#include <cstdio>
#include <cmath>
Buffer inputs[4]={{1,0},{1,1},{0,0},{0,1}};
std::atomic<int> hits{0},calls{0};
void process(long page,long){
    auto l=(float*)inputs[0].data[page],r=(float*)inputs[1].data[page];
    for(int i=0;i<block;i++)if(l[i]>.4f&&r[i]==-l[i])hits++;
    calls++;
}
int main(){
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    auto dll=LoadLibrary(L"build\\PCFFT-ASIO.dll");if(!dll)return 1;
    auto get=(decltype(&DllGetClassObject))GetProcAddress(dll,"DllGetClassObject");
    IClassFactory* f=nullptr;
    if(!get||FAILED(get(pcid,IID_IClassFactory,(void**)&f)))return 2;
    AudioDriver* d=nullptr;
    if(FAILED(f->CreateInstance(nullptr,pcid,(void**)&d)))return 3;
    f->Release();
    AudioLink sender;
    if(!sender.open(true))return 4;
    Callbacks cb{process};
    if(!d->init(nullptr)||d->createBuffers(inputs,4,block,&cb))return 5;
    auto result=d->start();
    printf("start %ld\n",result);
    if(!result){
        short wave[block][2]{};
        for(int i=0;i<block;i++){
            wave[i][0]=short(16384*sin(i*6.28318530718*10/block));
            wave[i][1]=-wave[i][0];
        }
        for(int j=0;j<20;j++){sender.push(wave,block,false);Sleep(12);}
        d->stop();
    }
    printf("callbacks %d stereo hits %d\n",calls.load(),hits.load());
    d->disposeBuffers();d->Release();FreeLibrary(dll);CoUninitialize();
    return hits>0?0:6;
}
