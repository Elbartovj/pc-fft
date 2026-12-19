#pragma once
#include <windows.h>
#include <algorithm>
#include <cstring>
#include <cstdint>

constexpr GUID pcid={0x982eabd2,0xa3bc,0x4596,{0x92,0xba,0xc0,0x8e,0x70,0x6d,0x09,0xb7}};
constexpr int block=512;
struct AudioLink {
    struct Ring {
        unsigned long long written;
        short samples[8192][2];
    };
    HANDLE gate=nullptr,map=nullptr,owner=nullptr;
    Ring* ring=nullptr;
    unsigned long long cursor=0;
    bool lock(){
        DWORD result=WaitForSingleObject(gate,2);
        return result==WAIT_OBJECT_0||result==WAIT_ABANDONED;
    }
    bool open(bool producer){
        if(producer){
            owner=CreateMutex(nullptr,FALSE,L"Local\\PCFFT.Source.982eabd2");
            if(!owner||GetLastError()==ERROR_ALREADY_EXISTS)return false;
        }
        gate=CreateMutex(nullptr,FALSE,L"Local\\PCFFT.Gate.982eabd2");
        map=CreateFileMapping(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Ring),L"Local\\PCFFT.Audio.982eabd2");
        if(!gate||!map)return false;
        ring=(Ring*)MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,sizeof(Ring));
        if(!ring||!lock())return false;
        cursor=ring->written;
        ReleaseMutex(gate);
        return true;
    }
    ~AudioLink(){
        if(ring)UnmapViewOfFile(ring);
        if(map)CloseHandle(map);
        if(gate)CloseHandle(gate);
        if(owner)CloseHandle(owner);
    }
    void push(const void* data,unsigned n,bool silent){
        if(!lock())return;
        auto src=(const unsigned char*)data;
        while(n){
            unsigned i=ring->written%8192,chunk=std::min(n,8192-i);
            if(silent)memset(ring->samples[i],0,chunk*4);
            else {memcpy(ring->samples[i],src,chunk*4);src+=chunk*4;}
            ring->written+=chunk;n-=chunk;
        }
        ReleaseMutex(gate);
    }
    void read(float* left,float* right){
        std::fill_n(left,block,0.f);std::fill_n(right,block,0.f);
        if(!lock())return;
        auto end=ring->written;
        if(end-cursor>block*4)cursor=end-2*block;
        for(int i=0;i<block && cursor<end;i++,cursor++){
            auto pair=ring->samples[cursor%8192];
            left[i]=pair[0]/32768.f;right[i]=pair[1]/32768.f;
        }
        ReleaseMutex(gate);
    }
};
