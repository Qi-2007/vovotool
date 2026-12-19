#pragma once
#include "temporary_field.hpp"

namespace underwaterMask {
std::atomic<bool> disabled{false};
std::atomic<int> status{0};
void(*originalLateTick)(void*,float,void*)=nullptr;

// The humanoid effect plugin checks CLOSE_UNDER_WATER_MOSAIC for both
// diving and swimming. Let it retire existing masks and update other effects.
void lateTick(void* self,float deltaTime,void* method){
    if(self&&disabled&&status==1){
        const P flag=base.load()+profile::active->underwaterMaskFlag;
        // The game may already suppress the mask during dialogue.
        if(read<uint8_t>(flag,0xff)==0){
            TemporaryField<uint8_t> suppress(flag,0,1);
            return originalLateTick(self,deltaTime,method);
        }
    }
    originalLateTick(self,deltaTime,method);
}

void install(P address){
    const auto& p=*profile::active;
    if(!pinsMatch(address,p.underwaterMaskPins)||read<uint8_t>(address+p.underwaterMaskFlag,0xff)>1){
        status=-1;
        return;
    }
    if(hookFunction((void*)(address+p.underwaterLateTick),(void*)lateTick,(void**)&originalLateTick)){
        status=-2;
        return;
    }
    status=1;
}
}
