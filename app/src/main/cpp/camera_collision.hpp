#pragma once
#include "temporary_field.hpp"

namespace cameraCollision {
std::atomic<bool> disabled{false};
std::atomic<int> status{0};
using Tick=void(*)(void*,double,void*,void*,void*,void*,void*);
Tick originalTick=nullptr;

// FCPGFOAPCLG receives an unboxed JPIPEBDMJPD by reference. Its own early
// return skips obstruction handling without changing the requested camera pose.
void tick(void* self,double dt,void* state,void* pose,void* extra,void* context,void* method){
    if(disabled&&status==1&&self&&state&&pose){
        const auto& l=offsets();
        const P data=(P)state;
        // Only the normal follow camera on the gameplay HUD. Keep Parallel,
        // Cinema, map and wish screens on the original path.
        if(read<int>(data+l.collisionCameraMode,-1)==0&&
           read<uint8_t>(data+l.collisionSkip,0xff)==0&&
           read<uint8_t>(data+l.collisionEventTarget,0xff)<=1&&
           contextPageIs(topUiContext(),u"InLevelMainPage")){
            TemporaryField<uint8_t> skip(data+l.collisionSkip,0,1);
            return originalTick(self,dt,state,pose,extra,context,method);
        }
    }
    originalTick(self,dt,state,pose,extra,context,method);
}

void install(P address){
    const auto& p=*profile::active;
    if(!pinsMatch(address,p.cameraCollisionPins)){status=-1;return;}
    if(hookFunction((void*)(address+p.cameraCollisionTick),(void*)tick,(void**)&originalTick)){
        status=-2;
        return;
    }
    status=1;
}
}
