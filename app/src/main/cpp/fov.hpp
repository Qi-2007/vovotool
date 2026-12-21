#pragma once
#include <atomic>
#include <cmath>
#include "feature_pins.hpp"
#include "temporary_field.hpp"
std::atomic<bool> fovEnabled{false},fovPreserveAim{true};
std::atomic<float> fovValue{90.f};
std::atomic<int> fovStatus{0};
std::atomic<unsigned long> fovSetterCalls{0},fovSetterOverrides{0},fovApplyCalls{0},fovApplyOverrides{0};
void(*originalFovSetter)(void*,float,void*)=nullptr;
void(*originalFovApply)(void*,void*,void*)=nullptr;
// The split-view controller feeds a single unmodified zoom angle to both
// cameras. Use it instead of a previous hook result, even on a mid-zoom toggle.
namespace fovZoom {
std::atomic<bool> ready{false};

float projected(float target,float initial,float current){
    // Perspective image scale is proportional to cot(FOV/2).
    constexpr double halfRadians=3.14159265358979323846/360.0;
    if(current==initial)return target;
    const double ratio=std::tan(current*halfRadians)/std::tan(initial*halfRadians);
    return static_cast<float>(std::atan(std::tan(target*halfRadians)*ratio)/halfRadians);
}

bool pairedCamera(P root,P camera){
    const auto& l=offsets();
    const P manager=read<P>(root+l.rootCamera);
    if(!classIs(manager,gameClasses().cameraManager))return false;
    const P map=read<P>(manager+l.cameraPairMap);
    if(!classIs(map,"Dictionary`2"))return false;
    const P entries=read<P>(map+l.cameraPairEntries);
    const int capacity=read<int>(entries+l.arrayLength);
    // The ARM64 int->camera dictionary has 24-byte entries, keyed by view
    // index (0/1). A free slot has a negative hash. Never retain managed refs.
    struct Entry { int hash,next,key,padding; P value; };
    static_assert(sizeof(Entry)==24);
    Entry slots[16];
    if(!entries||capacity<=0||capacity>16||
       !readMemory(entries+l.arrayData,slots,capacity*sizeof(Entry)))return false;
    for(int i=0;i<capacity;i++){
        const auto& e=slots[i];
        if(e.hash!=e.key||(e.key!=0&&e.key!=1)||!e.value)continue;
        if(classIs(e.value,gameClasses().world)&&read<P>(e.value+l.pairedUnityCamera)==camera)return true;
    }
    return false;
}
bool angles(P camera,float& initial,float& current){
    const auto& l=offsets();
    const P root=read<P>(base.load()+profile::active->singletonRoot);
    if(!root)return false;
    const P manager=read<P>(root+l.rootSceneMode);
    if(!classIs(manager,gameClasses().sceneModeManager))return false;
    const P controller=read<P>(manager+l.sceneModeController);
    if(!classIs(controller,gameClasses().splitController))return false;
    const int mode=read<int>(controller+l.splitViewMode);
    if(mode<1||mode>3||!camera||!classIs(camera,"Camera")||!pairedCamera(root,camera))return false;
    initial=read<float>(controller+l.splitBaseFov);
    current=read<float>(controller+l.splitCurrentFov);
    return initial>0.f&&initial<179.f&&current>0.f&&current<179.f;
}
}

bool fovTarget(P owner,bool fromState,float value,float& target){
    if(fovStatus!=1||!fovEnabled||!std::isfinite(value))return false;
    target=fovValue.load();
    if(owner&&fovZoom::ready){
        const P camera=fromState?read<P>(owner+offsets().fovStateCamera):owner;
        float initial,current;
        if(fovZoom::angles(camera,initial,current)){
            // An interactive zoom passing 30 degrees isn't an aiming transition.
            target=fovZoom::projected(target,initial,current);
            static thread_local int64_t nextLog=0;
            static thread_local float lastAngle=0;
            if(current!=lastAngle&&nowMs()>=nextLog){
                lastAngle=current;
                nextLog=nowMs()+1000;
                __android_log_print(ANDROID_LOG_INFO,"vovotool","Split FOV base=%.2f current=%.2f applied=%.2f",initial,current,target);
            }
            return true;
        }
    }
    return !fovPreserveAim||value>30.f;
}
void fovSetterHook(void* self,float value,void* method){
    fovSetterCalls++;
    float target;
    if(fovTarget((P)self,false,value,target)){value=target;fovSetterOverrides++;}
    originalFovSetter(self,value,method);
}
void fovApplyHook(void* self,void* state,void* method){
    fovApplyCalls++;
    double saved;
    float target;
    if(state&&fovEnabled&&readMemory((P)state,&saved,sizeof(saved))&&
       fovTarget((P)self,true,static_cast<float>(saved),target)){
        TemporaryField<double> overrideAngle((P)state,saved,double(target));
        fovApplyOverrides++;
        return originalFovApply(self,state,method);
    }
    originalFovApply(self,state,method);
}
void installFov(P address){
    if(!profile::active->fovSetter||!profile::active->fovApply){fovStatus=-1;return;}
    for(const auto& pin:profile::active->fovPins){unsigned char bytes[16]{};
        if(!readMemory(address+pin.rva,bytes,16)||std::memcmp(bytes,pin.bytes,16)){fovStatus=-1;return;}}
    if(hookFunction((void*)(address+profile::active->fovSetter),(void*)fovSetterHook,(void**)&originalFovSetter)||
       hookFunction((void*)(address+profile::active->fovApply),(void*)fovApplyHook,(void**)&originalFovApply)){
        fovStatus=-2;return;
    }
    fovZoom::ready=pinsMatch(address,profile::active->fovZoomPins);
    fovStatus=1;
}
