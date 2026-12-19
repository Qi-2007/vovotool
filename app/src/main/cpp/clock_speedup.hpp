#pragma once
#include "temporary_field.hpp"

namespace clockSpeedup {
std::atomic<bool> requested{false};
std::atomic<int> status{0},completed{0};
float(*originalTick)(void*,void*)=nullptr;

// The normal clock animation calls back into the page directly. Camera
// transitions use one of two closures that capture the same page.
bool adjustingClock(P action){
    if(!classIs(action,"Action"))return false;
    const auto& l=offsets();
    const auto& c=gameClasses();
    P page=read<P>(action+l.clockCallbackOwner);
    if(classIs(page,c.clockStampCallback))page=read<P>(page+l.clockStampPage);
    else if(classIs(page,c.clockHourCallback))page=read<P>(page+l.clockHourPage);
    if(!classIs(page,c.clockPage)||read<int>(page+l.pageLoaded)!=3||
       read<uint8_t>(page+l.clockAdjusting)!=1||read<uint8_t>(page+l.clockClosing,1)!=0)return false;
    const P view=read<P>(page+l.clockView);
    return classIs(view,"MonoInLevelClockPage")&&read<uint8_t>(view+l.clockCanUse,1)==0;
}

// LevelTimeManager.TargetTick advances the animation and completes it when
// _targetTickTime reaches _targetInternalHour. Leave the selected time,
// simulation speed, callback and camera cleanup entirely with the game.
float targetTick(void* self,void* method){
    const P object=(P)self;
    const auto& l=offsets();
    if(requested&&status==1&&windowFocused&&classIs(object,"LevelTimeManager")&&
       read<int>(object+l.clockState)==1){
        const P callback=read<P>(object+l.clockCallback);
        const float elapsed=read<float>(object+l.clockElapsed,-1.f);
        const float duration=read<float>(object+l.clockDuration);
        if(elapsed>=0.f&&elapsed<duration&&std::isfinite(duration)&&adjustingClock(callback)){
            TemporaryField<float> progress(object+l.clockElapsed,elapsed,duration);
            const float result=originalTick(self,method);
            if(!read<P>(object+l.clockCallback,callback))completed++;
            return result;
        }
    }
    return originalTick(self,method);
}

void install(P address){
    const auto& p=*profile::active;
    if(!pinsMatch(address,p.clockSpeedupPins)){status=-1;return;}
    if(hookFunction((void*)(address+p.clockTargetTick),(void*)targetTick,(void**)&originalTick)){
        status=-2;
        return;
    }
    status=1;
}
}
