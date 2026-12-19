#pragma once
#include <unknwn.h>
#include "link.h"
#pragma pack(push,4)
struct Channel {long index,input,active,group,type;char name[32];};
struct ClockSource {long index,channel,group,current;char name[32];};
struct Buffer {long input,index;void* data[2];};
struct Callbacks {
    void (*swap)(long,long);
    void (*rateChanged)(double);
    long (*message)(long,long,void*,double*);
    void* (*timed)(void*,long,long);
};
struct Position {unsigned long hi,lo;};
#pragma pack(pop)
struct AudioDriver: IUnknown {
    virtual long init(void*)=0;
    virtual void getDriverName(char*)=0;
    virtual long getDriverVersion()=0;
    virtual void getErrorMessage(char*)=0;
    virtual long start()=0;
    virtual long stop()=0;
    virtual long getChannels(long*,long*)=0;
    virtual long getLatencies(long*,long*)=0;
    virtual long getBufferSize(long*,long*,long*,long*)=0;
    virtual long canSampleRate(double)=0;
    virtual long getSampleRate(double*)=0;
    virtual long setSampleRate(double)=0;
    virtual long getClockSources(ClockSource*,long*)=0;
    virtual long setClockSource(long)=0;
    virtual long getSamplePosition(Position*,Position*)=0;
    virtual long getChannelInfo(Channel*)=0;
    virtual long createBuffers(Buffer*,long,long,Callbacks*)=0;
    virtual long disposeBuffers()=0;
    virtual long controlPanel()=0;
    virtual long future(long,void*)=0;
    virtual long outputReady()=0;
};
