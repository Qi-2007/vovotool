#pragma once
#include "temporary_field.hpp"

namespace climbRecenter {
std::atomic<bool> disabled{false};
std::atomic<int> status{0};
using Tick=void(*)(void*,double,void*,void*,void*);
Tick originalTick=nullptr;

void tick(void* self,double dt,void* state,void* pose,void* method){
    if(disabled&&status==1&&self&&state&&pose){
        const auto& l=offsets();
        const P data=(P)state;
        const P page=topUiContext();
        const P hud=page?read<P>(page+l.pageComponent):0;
        if(read<int>(data+l.followCameraMode,-1)==cameraCollision::parallel&&
           classIs(hud,"MonoInLevelMainPage")&&
           read<int>(hud+l.collisionPanelState,-1)==cameraCollision::climb&&
           read<uint8_t>(data+l.followManualRotation,0xff)==0){
            // FollowRotateParallel clears its automatic rotation timer on
            // manual input. Keep the native orbit, input deltas and pitch limits.
            TemporaryField<uint8_t> manual(data+l.followManualRotation,0,1);
            originalTick(self,dt,state,pose,method);
            if(read<int>(data+l.followPreviousMode,-1)==cameraCollision::normal)
                __android_log_print(ANDROID_LOG_INFO,"vovotool","Climb camera enter: auto rotation=%u",
                                    unsigned(read<uint8_t>(data+l.followAutoRotation,0xff)));
            return;
        }
    }
    originalTick(self,dt,state,pose,method);
}
void install(P address){
    const auto& p=*profile::active;
    if(!pinsMatch(address,p.climbCameraPins)||!pinsMatch(address,p.climbRecenterPins)){
        status=-1;
        return;
    }
    status=hookFunction((void*)(address+p.climbFollowTick),(void*)tick,(void**)&originalTick)?-2:1;
}
}
