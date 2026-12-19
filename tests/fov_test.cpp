#include <atomic>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <cassert>
#include <cstdio>
#include <limits>
using P=uintptr_t;
unsigned char memory[0x40000]{};
template<class T>T read(P p,T fallback={}){if(p+sizeof(T)>sizeof(memory))return fallback;T v;std::memcpy(&v,memory+p,sizeof(v));return v;}
template<class T>void write(P p,T v){assert(p+sizeof(T)<=sizeof(memory));std::memcpy(memory+p,&v,sizeof(v));}
bool readMemory(P p,void* v,size_t n){if(p+n>sizeof(memory))return false;std::memcpy(v,memory+p,n);return true;}
int(*hookFunction)(void*,void*,void**)=nullptr;
#include "profile.hpp"
#include "fov.hpp"
static int setterCalls,applyCalls;
static float observedSetter;
static double observedApply;
void fakeSetter(void*,float value,void*){setterCalls++;observedSetter=value;}
void fakeApply(void*,void* state,void*){applyCalls++;if(state)observedApply=read<double>((P)state);}
int main(){
    auto mock=profile::cn;profile::active=&mock;
    fovStatus=1;originalFovSetter=fakeSetter;originalFovApply=fakeApply;
    fovValue=90.f;fovPreserveAim=true;
    fovEnabled=false;fovSetterHook(nullptr,45.f,nullptr);
    assert(setterCalls==1&&observedSetter==45.f);
    fovEnabled=true;fovSetterHook(nullptr,45.f,nullptr);
    assert(observedSetter==90.f&&fovSetterOverrides==1);
    fovSetterHook(nullptr,25.f,nullptr);assert(observedSetter==25.f);
    fovSetterHook(nullptr,30.f,nullptr);assert(observedSetter==30.f);
    fovSetterHook(nullptr,30.1f,nullptr);assert(observedSetter==90.f);
    fovPreserveAim=false;fovSetterHook(nullptr,25.f,nullptr);assert(observedSetter==90.f);
    const float nan=std::numeric_limits<float>::quiet_NaN();
    fovSetterHook(nullptr,nan,nullptr);assert(std::isnan(observedSetter)&&fovSetterOverrides==3);
    write<double>(0x1000,45.0);write<double>(0x1008,12.5);
    fovPreserveAim=true;fovApplyHook(nullptr,(void*)0x1000,nullptr);
    assert(applyCalls==1&&observedApply==90.0);
    assert(read<double>(0x1000)==45.0&&read<double>(0x1008)==12.5&&fovApplyOverrides==1);
    write<double>(0x1000,25.0);fovApplyHook(nullptr,(void*)0x1000,nullptr);
    assert(applyCalls==2&&observedApply==25.0&&read<double>(0x1000)==25.0&&fovApplyOverrides==1);
    fovPreserveAim=false;fovApplyHook(nullptr,(void*)0x1000,nullptr);
    assert(applyCalls==3&&observedApply==90.0&&read<double>(0x1000)==25.0&&fovApplyOverrides==2);
    fovApplyHook(nullptr,nullptr,nullptr);assert(applyCalls==4&&fovApplyOverrides==2);
    fovStatus=-1;fovApplyHook(nullptr,(void*)0x1000,nullptr);
    assert(applyCalls==5&&observedApply==25.0&&fovApplyOverrides==2);
    mock.fovApply=0;fovStatus=0;installFov(0x1000);assert(fovStatus==-1);
    puts("PASS: fov setter/state override, aim preservation, NaN guard, state restoration and unsupported profile isolation");
}
