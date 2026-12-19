#pragma once
#include <atomic>
// Consume EventCamera timeline events without queueing the burst close-up
// camera movement; the event dispatcher still treats the event as handled.
std::atomic<bool> burstAnimationEnabled{false};
std::atomic<int> burstAnimationStatus{0};
std::atomic<unsigned long> burstAnimationCalls{0},burstAnimationSkipped{0};
bool(*originalEventCameraHandler)(void*,void*,void*)=nullptr;
bool eventCameraHandlerHook(void* self,void* event,void* method){
    burstAnimationCalls++;
    if(burstAnimationStatus==1&&burstAnimationEnabled){burstAnimationSkipped++;return true;}
    return originalEventCameraHandler(self,event,method);
}
void installBurstAnimation(P address){
    if(!profile::active->eventCameraHandler){burstAnimationStatus=-1;return;}
    for(const auto& pin:profile::active->eventCameraPins){unsigned char bytes[16]{};
        if(!readMemory(address+pin.rva,bytes,16)||std::memcmp(bytes,pin.bytes,16)){burstAnimationStatus=-1;return;}}
    if(hookFunction((void*)(address+profile::active->eventCameraHandler),(void*)eventCameraHandlerHook,(void**)&originalEventCameraHandler)){
        burstAnimationStatus=-2;return;
    }
    burstAnimationStatus=1;
}
