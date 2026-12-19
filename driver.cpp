#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <wrl/client.h>
#include <atomic>
#include <thread>
#include "pcasio.h"
using Microsoft::WRL::ComPtr;
static std::atomic<long> objects{0};
constexpr long invalid=-998, unavailable=-1000;
struct Driver final: AudioDriver {
    std::atomic<ULONG> refs{1};
    std::atomic<bool> running{false};
    std::atomic<unsigned long long> position{0};
    std::thread thread;
    Callbacks cb{};
    bool used[4]{};
    float buffers[4][2][block]{};
    HANDLE ready=CreateEvent(nullptr,FALSE,FALSE,nullptr);
    Driver(){++objects;}
    ~Driver(){stop();if(ready)CloseHandle(ready);--objects;}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** p)override{
        if(!p)return E_POINTER;
        *p=nullptr;
        if(id!=pcid&&id!=IID_IUnknown)return E_NOINTERFACE;
        *p=static_cast<AudioDriver*>(this);AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
    ULONG STDMETHODCALLTYPE Release()override{auto n=--refs;if(!n)delete this;return n;}
    long init(void*)override{return ready?1:0;}
    void getDriverName(char* s)override{strcpy_s(s,32,"PC FFT");}
    long getDriverVersion()override{return 1;}
    void getErrorMessage(char* s)override{strcpy_s(s,124,"PC FFT: check Windows default playback device");}
    long getChannels(long* in,long* out)override{*in=*out=2;return 0;}
    long getLatencies(long* in,long* out)override{*in=block;*out=2*block;return 0;}
    long getBufferSize(long* a,long* b,long* pref,long* step)override{*a=*b=*pref=block;*step=0;return 0;}
    long canSampleRate(double rate)override{return rate==44100?0:unavailable;}
    long getSampleRate(double* rate)override{*rate=44100;return 0;}
    long setSampleRate(double rate)override{return canSampleRate(rate);}
    long getClockSources(ClockSource* c,long* n)override{
        if(!c||*n<1)return invalid;
        *n=1;*c={0,-1,-1,1,"Windows"};return 0;
    }
    long setClockSource(long n)override{return n?invalid:0;}
    long getSamplePosition(Position* p,Position* time)override{
        auto frames=position.load();
        auto ns=GetTickCount64()*1000000ULL;
        *p={ULONG(frames>>32),ULONG(frames)};*time={ULONG(ns>>32),ULONG(ns)};return 0;
    }
    long getChannelInfo(Channel* c)override{
        if(!c||c->index<0||c->index>1)return invalid;
        c->group=0;c->type=19; // Float32LSB
        c->active=used[(c->input?0:2)+c->index];
        sprintf_s(c->name,"%s %c",c->input?"PC FFT":"Windows",c->index?'R':'L');return 0;
    }
    long createBuffers(Buffer* b,long n,long size,Callbacks* callbacks)override{
        if(!b||!callbacks||!callbacks->swap||size!=block||n<1||n>4||running)return invalid;
        disposeBuffers();
        for(int i=0;i<n;i++){
            if(b[i].index<0||b[i].index>1)return invalid;
            int k=(b[i].input?0:2)+b[i].index;
            if(used[k])return invalid;
            used[k]=true;
            for(int j=0;j<2;j++)b[i].data[j]=buffers[k][j];
        }
        cb=*callbacks;return 0;
    }
    long disposeBuffers()override{stop();cb={};memset(used,0,sizeof(used));memset(buffers,0,sizeof(buffers));return 0;}
    long controlPanel()override{return unavailable;}
    long future(long,void*)override{return unavailable;}
    long outputReady()override{return unavailable;}
    void process(){
        AudioLink link;
        if(!link.open(false))return;
        ComPtr<IMMDeviceEnumerator> e;
        ComPtr<IMMDevice> device;
        ComPtr<IAudioClient> client;
        ComPtr<IAudioRenderClient> out;
        WAVEFORMATEX fmt{WAVE_FORMAT_IEEE_FLOAT,2,44100,352800,8,32,0};
        UINT32 capacity=0;
        if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&e)))||
           FAILED(e->GetDefaultAudioEndpoint(eRender,eMultimedia,&device))||
           FAILED(device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,&client))||
           FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM|
             AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,1000000,0,&fmt,nullptr))||
           FAILED(client->GetBufferSize(&capacity))||capacity<block||
           FAILED(client->GetService(IID_PPV_ARGS(&out)))||FAILED(client->Start()))return;
        SetEvent(ready);
        int page=0;
        while(running){
            UINT32 queued=0;
            if(FAILED(client->GetCurrentPadding(&queued)))break;
            if(queued>2*block||capacity-queued<block){Sleep(2);continue;}
            link.read(buffers[0][page],buffers[1][page]);
            cb.swap(page,1);
            BYTE* ptr=nullptr;
            if(FAILED(out->GetBuffer(block,&ptr)))break;
            auto dest=reinterpret_cast<float*>(ptr);
            for(int i=0;i<block;i++){
                dest[2*i]=buffers[2][page][i];
                dest[2*i+1]=buffers[3][page][i];
            }
            if(FAILED(out->ReleaseBuffer(block,0)))break;
            page^=1;position+=block;
        }
        client->Stop();
    }
    long start()override{
        if(!cb.swap||running)return invalid;
        stop();ResetEvent(ready);position=0;running=true;
        try{
            thread=std::thread([this]{
                if(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))){
                    process();CoUninitialize();
                }
                running=false;SetEvent(ready);
            });
        }catch(...){running=false;return unavailable;}
        if(WaitForSingleObject(ready,4000)!=WAIT_OBJECT_0||!running){stop();return unavailable;}
        return 0;
    }
    long stop()override{running=false;if(thread.joinable())thread.join();return 0;}
};
struct Factory final: IClassFactory {
    std::atomic<ULONG> refs{1};
    Factory(){++objects;}
    ~Factory(){--objects;}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** p)override{
        if(!p)return E_POINTER;
        *p=nullptr;if(id!=IID_IUnknown&&id!=IID_IClassFactory)return E_NOINTERFACE;
        *p=this;AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
    ULONG STDMETHODCALLTYPE Release()override{auto n=--refs;if(!n)delete this;return n;}
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer,REFIID id,void** p)override{
        if(outer)return CLASS_E_NOAGGREGATION;
        auto d=new(std::nothrow) Driver;
        if(!d)return E_OUTOFMEMORY;
        auto result=d->QueryInterface(id,p);d->Release();return result;
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL on)override{objects+=on?1:-1;return S_OK;}
};
STDAPI DllGetClassObject(REFCLSID cls,REFIID id,void** p){
    if(cls!=pcid)return CLASS_E_CLASSNOTAVAILABLE;
    auto f=new(std::nothrow) Factory;
    if(!f)return E_OUTOFMEMORY;
    auto result=f->QueryInterface(id,p);f->Release();return result;
}
STDAPI DllCanUnloadNow(){return objects?S_FALSE:S_OK;}

