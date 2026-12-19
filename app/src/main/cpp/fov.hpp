#pragma once
#include <atomic>
#include <cmath>
// Override the gameplay camera FOV per frame (CameraStateMgr state copy) and
// script Camera.set_fieldOfView calls. Aiming cameras (<=30 degrees) can be kept.
std::atomic<bool> fovEnabled{false},fovPreserveAim{true};
std::atomic<float> fovValue{90.f};
std::atomic<int> fovStatus{0};
std::atomic<unsigned long> fovSetterCalls{0},fovSetterOverrides{0},fovApplyCalls{0},fovApplyOverrides{0};
void(*originalFovSetter)(void*,float,void*)=nullptr;
void(*originalFovApply)(void*,void*,void*)=nullptr;
bool fovAllowed(float value){
    return fovStatus==1&&fovEnabled&&std::isfinite(value)&&
        (!fovPreserveAim||value>30.f);
}
void fovSetterHook(void* self,float value,void* method){
    fovSetterCalls++;
    if(fovAllowed(value)){value=fovValue.load();fovSetterOverrides++;}
    originalFovSetter(self,value,method);
}
void fovApplyHook(void* self,void* state,void* method){
    fovApplyCalls++;
    double saved=0;
    bool overrideValue=false;
    if(fovStatus==1&&fovEnabled&&state&&readMemory((P)state,&saved,sizeof(saved))&&std::isfinite(saved)){
        const float value=static_cast<float>(saved);
        if(fovAllowed(value)){
            write<double>((P)state,double(fovValue.load()));
            overrideValue=true;
            fovApplyOverrides++;
        }
    }
    originalFovApply(self,state,method);
    if(overrideValue)write<double>((P)state,saved);
}
void installFov(P address){
    if(!profile::active->fovSetter||!profile::active->fovApply){fovStatus=-1;return;}
    for(const auto& pin:profile::active->fovPins){unsigned char bytes[16]{};
        if(!readMemory(address+pin.rva,bytes,16)||std::memcmp(bytes,pin.bytes,16)){fovStatus=-1;return;}}
    if(hookFunction((void*)(address+profile::active->fovSetter),(void*)fovSetterHook,(void**)&originalFovSetter)||
       hookFunction((void*)(address+profile::active->fovApply),(void*)fovApplyHook,(void**)&originalFovApply)){
        fovStatus=-2;return;
    }
    fovStatus=1;
}
