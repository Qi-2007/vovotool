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
#include <android/log.h>
std::atomic<P> base{0};
int64_t nowMs(){return 0;}
bool classIs(P p,const char* name){
    if(p==0x10000)return !strcmp(name,gameClasses().sceneModeManager);
    if(p==0x11000)return !strcmp(name,gameClasses().splitController);
    if(p==0x12000)return !strcmp(name,gameClasses().cameraManager);
    if(p==0x13000)return !strcmp(name,"Dictionary`2");
    if(p==0x15000||p==0x16000)return !strcmp(name,gameClasses().world);
    return (p==0x17000||p==0x18000||p==0x20000)&&!strcmp(name,"Camera");
}
#include "fov.hpp"
static int setterCalls,applyCalls;
static float observedSetter;
static double observedApply;
void fakeSetter(void*,float value,void*){setterCalls++;observedSetter=value;}
void fakeApply(void*,void* state,void*){applyCalls++;if(state)observedApply=read<double>((P)state);}
void zoomTest(const profile::Profile& config){
    auto mock=config;
    mock.singletonRoot=0x2000;
    profile::active=&mock;
    memset(memory,0,sizeof(memory));
    const auto& l=offsets();
    write<P>(0x2000,0x3000);
    write<P>(0x3000+l.rootSceneMode,0x10000);
    write<P>(0x10000+l.sceneModeController,0x11000);
    write<int>(0x11000+l.splitViewMode,2);
    write<float>(0x11000+l.splitBaseFov,60.f);
    write<float>(0x11000+l.splitCurrentFov,60.f);
    write<P>(0x3000+l.rootCamera,0x12000);
    write<P>(0x12000+l.cameraPairMap,0x13000);
    write<P>(0x13000+l.cameraPairEntries,0x14000);
    write<int>(0x14000+l.arrayLength,3);
    for(int i=0;i<2;i++){
        const P entry=0x14000+l.arrayData+24*(1-i);
        write<int>(entry,i);write<int>(entry+8,i);write<P>(entry+16,0x15000+i*0x1000);
        write<P>(0x15000+i*0x1000+l.pairedUnityCamera,0x17000+i*0x1000);
    }
    write<P>(0x19000+l.fovStateCamera,0x18000);
    fovZoom::ready=true;
    fovStatus=1;fovEnabled=true;fovValue=90;fovPreserveAim=true;
    auto left=(void*)0x17000;
    auto zoom=[&](float current,float expected){
        write<float>(0x11000+l.splitCurrentFov,current);
        write<double>(0x1000,current);
        fovSetterHook(left,current,nullptr);
        fovApplyHook((void*)0x19000,(void*)0x1000,nullptr);
        assert(std::abs(observedSetter-expected)<.001&&std::abs(observedApply-expected)<.001);
        assert(read<double>(0x1000)==current);
    };
    zoom(60,90);
    zoom(32.20423f,53.13010f); // 2x at both FOVs
    zoom(16.42642f,28.07249f); // 4x, crosses the aim threshold
    fovPreserveAim=false;
    zoom(32.20423f,53.13010f);
    fovEnabled=false;zoom(32.20423f,32.20423f);
    fovEnabled=true;fovValue=60;zoom(32.20423f,32.20423f);
    fovValue=90;zoom(60,90);
    write<float>(0x11000+l.splitCurrentFov,40);
    fovSetterHook((void*)0x20000,40,nullptr);assert(observedSetter==90); // unrelated
    fovZoom::ready=false;zoom(40,90);
    fovZoom::ready=true;
    write<float>(0x11000+l.splitBaseFov,0);zoom(40,90);
    write<float>(0x11000+l.splitBaseFov,60);
    write<int>(0x11000+l.splitViewMode,0);zoom(40,90);
    write<int>(0x11000+l.splitViewMode,3);zoom(60,90);
    fovZoom::ready=false;
    profile::active=&config;
}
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
    zoomTest(profile::cn);zoomTest(profile::global);
    puts("PASS: proportional split zoom, fov setter/state override, aim preservation, NaN guard, state restoration and unsupported profile isolation");
}
