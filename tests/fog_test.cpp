#include <atomic>
#include <cstdint>
#include <cstring>
#include <cassert>
#include <cstdio>
using P=uintptr_t;
unsigned char memory[0x40000]{};
template<class T>T read(P p,T fallback={}){if(p+sizeof(T)>sizeof(memory))return fallback;T v;std::memcpy(&v,memory+p,sizeof(v));return v;}
template<class T>void write(P p,T v){assert(p+sizeof(T)<=sizeof(memory));std::memcpy(memory+p,&v,sizeof(v));}
bool readMemory(P p,void* v,size_t n){if(p+n>sizeof(memory))return false;std::memcpy(v,memory+p,n);return true;}
int(*hookFunction)(void*,void*,void**)=nullptr;
std::atomic<P> base{0x1000};
#include "profile.hpp"
#include "fog.hpp"
static int updateCalls,uploadCalls,flagDuringUpload=-1;
static void fakeUpdate(void*,void*){updateCalls++;}
static void fakeUpload(void* settings){uploadCalls++;flagDuringUpload=read<uint8_t>((P)settings+offsets().fogRenderFlag);}
static void reset(){
    std::memset(memory,0,sizeof(memory));
    updateCalls=uploadCalls=0;flagDuringUpload=-1;
    fogCalls=0;fogCleared=0;fogDisabled=false;fogStatus=1;
    originalFogUpdate=fakeUpdate;fogUploadSettings=fakeUpload;
    write<P>(0x1000+profile::active->fogSettingsSlot,0x1800);
    write<uint8_t>(0x1800+offsets().fogRenderFlag,1);
    write<uint32_t>(0x1800+offsets().fogMode,4);
}
int main(){
    auto mock=profile::global;
    mock.fogSettingsSlot=0x100;
    mock.layout.fogRenderFlag=0x40;
    mock.layout.fogMode=0x44;
    profile::active=&mock;
    reset();
    fogUpdateHook((void*)0x3000,nullptr);
    assert(updateCalls==1&&uploadCalls==0&&fogCleared==0);
    assert(read<uint8_t>(0x1800+offsets().fogRenderFlag)==1&&read<uint32_t>(0x1800+offsets().fogMode)==4);

    reset();fogDisabled=true;
    fogUpdateHook((void*)0x3000,nullptr);
    assert(updateCalls==0&&uploadCalls==1&&fogCleared==1);
    assert(flagDuringUpload==0);
    assert(read<uint8_t>(0x1800+offsets().fogRenderFlag)==1);
    assert(read<uint32_t>(0x1800+offsets().fogMode)==0);

    // A disabled flag is passed as zero even if RenderSettings.fog was already false.
    reset();fogDisabled=true;write<uint8_t>(0x1800+offsets().fogRenderFlag,0);
    fogUpdateHook((void*)0x3000,nullptr);
    assert(uploadCalls==1&&flagDuringUpload==0&&read<uint8_t>(0x1800+offsets().fogRenderFlag)==0);

    // Missing global settings object falls back to the original update.
    reset();fogDisabled=true;write<P>(0x1000+profile::active->fogSettingsSlot,0);
    fogUpdateHook((void*)0x3000,nullptr);
    assert(updateCalls==1&&uploadCalls==0&&fogCleared==0);

    reset();fogStatus=-1;fogDisabled=true;
    fogUpdateHook((void*)0x3000,nullptr);
    assert(updateCalls==1&&uploadCalls==0&&fogCleared==0);

    mock.fogUpload=0;fogStatus=0;installFog(0x1000);assert(fogStatus==-1);
    puts("PASS: fog update forces RenderSettings fog off, uploads defaults, restores flag and skips Enviro pass");
}
