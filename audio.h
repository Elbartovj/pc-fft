#pragma once
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audioclientactivationparams.h>
#include "link.h"
#include <wrl.h>
#include <vector>
#include "capture.h"
using namespace Microsoft::WRL;
using namespace std;
inline void check(HRESULT h){if(FAILED(h))throw h;}

struct Activated final : RuntimeClass<RuntimeClassFlags<ClassicCom>, IActivateAudioInterfaceCompletionHandler,FtmBase>{
    HANDLE ready=CreateEvent(nullptr,TRUE,FALSE,nullptr);
    ~Activated(){if(ready)CloseHandle(ready);}
    HRESULT STDMETHODCALLTYPE ActivateCompleted(IActivateAudioInterfaceAsyncOperation*) override{
        SetEvent(ready);return S_OK;
    }
};
inline ComPtr<IAudioClient> loopback(DWORD pid){
    AUDIOCLIENT_ACTIVATION_PARAMS p{};
    p.ActivationType=AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
    p.ProcessLoopbackParams.TargetProcessId=pid?pid:GetCurrentProcessId();
    p.ProcessLoopbackParams.ProcessLoopbackMode=pid?PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE:
        PROCESS_LOOPBACK_MODE_EXCLUDE_TARGET_PROCESS_TREE;
    PROPVARIANT v{};
    v.vt=VT_BLOB;v.blob={sizeof(p),reinterpret_cast<BYTE*>(&p)};
    auto done=Make<Activated>();
    ComPtr<IActivateAudioInterfaceAsyncOperation> op;
    check(ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK,__uuidof(IAudioClient),&v,done.Get(),&op));
    if(WaitForSingleObject(done->ready,4000)!=WAIT_OBJECT_0)throw HRESULT_FROM_WIN32(ERROR_TIMEOUT);
    HRESULT hr;
    ComPtr<IUnknown> obj;
    check(op->GetActivateResult(&hr,&obj));check(hr);
    ComPtr<IAudioClient> client;check(obj.As(&client));return client;
}
struct Settings {
    DWORD pid=0;
    bool native=false;

};
struct Engine {
    atomic<bool> live{false};
    atomic<int> low{0},high{63},gain{12},fall{180};
    mutex guard;
    Spectrum display;
    float level=0;
    wstring message=L"Prêt";
    thread worker;
    void stop(){live=false;if(worker.joinable())worker.join();}
    ~Engine(){stop();}
    void run(Settings cfg){
        HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);

        wstring stage=L"Capture Windows";
        try{
            check(init);
            WAVEFORMATEX fmt{WAVE_FORMAT_PCM,2,44100,176400,4,16,0};
            auto client=loopback(cfg.pid);
            check(client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_LOOPBACK,200000,0,&fmt,nullptr));
            ComPtr<IAudioCaptureClient> in;check(client->GetService(IID_PPV_ARGS(&in)));
            AudioLink bridge;

            if(cfg.native){
                stage=L"PC FFT déjà utilisé";
                if(!bridge.open(true))throw E_FAIL;
            }
            stage=L"Capture Windows";
            check(client->Start());
            Analyzer left,right;
            ULONGLONG prev=GetTickCount64(),last=prev;
            Spectrum smooth;
            {lock_guard lock(guard);message=L"Analyse active";
             if(cfg.native)message+=L"   •   PC FFT ASIO";
            }
            while(live){
                Sleep(4);
                stage=L"Capture Windows";
                UINT32 count=0;check(in->GetNextPacketSize(&count));
                for(int i=0;count && i<32;i++){
                    BYTE* data=nullptr;DWORD flags=0;
                    check(in->GetBuffer(&data,&count,&flags,nullptr,nullptr));
                    bool silent=(flags&AUDCLNT_BUFFERFLAGS_SILENT)!=0;
                    auto s=reinterpret_cast<short*>(data);
                    for(UINT32 j=0;j<count;j++){
                        left.push(silent?0:s[2*j]/32768.f);
                        right.push(silent?0:s[2*j+1]/32768.f);
                    }
                    if(cfg.native){stage=L"PC FFT ASIO";bridge.push(data,count,silent);}
                    stage=L"Capture Windows";
                    check(in->ReleaseBuffer(count));last=GetTickCount64();
                    check(in->GetNextPacketSize(&count));
                }
                auto now=GetTickCount64();if(now-prev<16)continue;
                auto a=left.analyze(44100),b=right.analyze(44100);
                float mult=powf(10.f,gain/20.f), decay=expf(-float(now-prev)/max(1,fall.load()));
                prev=now;
                for(int j=0;j<64;j++){
                    float v=now-last>60?0.f:max(a.bands[j],b.bands[j])*mult;
                    smooth.bands[j]=max(min(1.f,v),smooth.bands[j]*decay);
                }
                float val=smooth.peak(low/63.f,high/63.f);
                lock_guard lock(guard);display=smooth;level=val;
            }
            client->Stop();
            lock_guard lock(guard);message=L"Arrêté";
        }catch(HRESULT h){
            wchar_t code[32];swprintf_s(code,L" (0x%08lX)",h);
            lock_guard lock(guard);message=stage+code;
        }

        if(SUCCEEDED(init))CoUninitialize();
        live=false;
    }
};


