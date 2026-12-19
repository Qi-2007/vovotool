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
#include "profile.hpp"
#include "event_camera.hpp"
static int originalCalls;
static bool originalResult;
bool fakeOriginal(void*,void*,void*){originalCalls++;return originalResult;}
int main(){
    auto mock=profile::cn;profile::active=&mock;
    burstAnimationStatus=1;originalEventCameraHandler=fakeOriginal;
    originalResult=false;burstAnimationEnabled=false;
    assert(!eventCameraHandlerHook(nullptr,nullptr,nullptr)&&originalCalls==1&&burstAnimationSkipped==0);
    burstAnimationEnabled=true;
    assert(eventCameraHandlerHook(nullptr,nullptr,nullptr)&&originalCalls==1&&burstAnimationSkipped==1);
    originalResult=true;burstAnimationEnabled=false;
    assert(eventCameraHandlerHook(nullptr,nullptr,nullptr)&&originalCalls==2);
    burstAnimationEnabled=true;burstAnimationStatus=-1;
    assert(eventCameraHandlerHook(nullptr,nullptr,nullptr)&&originalCalls==3&&burstAnimationSkipped==1);
    mock.eventCameraHandler=0;burstAnimationStatus=0;installBurstAnimation(0x1000);assert(burstAnimationStatus==-1);
    puts("PASS: event camera hook skips burst camera event only when enabled, preserves original return otherwise");
}
