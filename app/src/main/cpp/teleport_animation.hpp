#pragma once
#include "temporary_field.hpp"
namespace teleport {
std::atomic<bool> requested{false};
std::atomic<int> status{0},animations{0},fades{0},delays{0};
using OnEvent=bool(*)(void*,void*,void*);
using BlackScreen=void(*)(void*,float,float,float,void*,void*,void*,void*,bool,void*);
using TransmitByServer=bool(*)(void*,void*,void*);
OnEvent originalEvent=nullptr;
BlackScreen originalBlackScreen=nullptr;
TransmitByServer originalByServer=nullptr;

bool active(){return requested&&status==1&&windowFocused;}

bool onEvent(void* self,void* event,void* method){
    const auto& l=offsets();
    if(active()&&event&&read<int>((P)event+l.transmitEventId,-1)==0x60&&
       classIs((P)self,gameClasses().transmitHandler)&&classIs((P)event,gameClasses().transmitEvent)){
        const P field=(P)event+l.transmitMode;
        const int mode=read<int>(field,-1);
        // QuickV2 (5) consumes a separate object rather than the destination
        // fields used by DirectlySetPos (3). Leave that path and unknown modes alone.
        if(mode>=0&&mode<=9&&mode!=3&&mode!=5){
            TemporaryField<int> direct(field,mode,3);
            animations++;
            return originalEvent(self,event,method);
        }
    }
    return originalEvent(self,event,method);
}

// ShowBlackScreenInternal is shared with quests. Only the exact BL inside
// BaseActor.TransmitPlayerByClientOnly supplies these fixed transition times.
void dispatchBlackScreen(P caller,void* self,float fadeIn,float hold,float fadeOut,
                         void* callback,void* finish,void* task,void* text,bool disableAsync,void* method){
    if(active()&&caller==base.load()+profile::active->transmitFadeCall+4&&
       fadeIn==0.5f&&hold==1.f&&fadeOut==0.5f){
        fadeIn=hold=fadeOut=0.f;
        fades++;
    }
    originalBlackScreen(self,fadeIn,hold,fadeOut,callback,finish,task,text,disableAsync,method);
}
void blackScreen(void* self,float fadeIn,float hold,float fadeOut,void* callback,void* finish,
                 void* task,void* text,bool disableAsync,void* method){
    dispatchBlackScreen((P)__builtin_return_address(0),self,fadeIn,hold,fadeOut,
                        callback,finish,task,text,disableAsync,method);
}

bool byServer(void* self,void* request,void* method){
    if(active()&&request){
        // The request is a by-ref unboxed TransmitRequest. Only the additional
        // loading UI close delay is changed, leaving the completion checks intact.
        const P field=(P)request+offsets().transmitCloseDelay;
        const float delay=read<float>(field);
        if(std::isfinite(delay)&&delay>0.f){
            TemporaryField<float> zero(field,delay,0.f);
            delays++;
            return originalByServer(self,request,method);
        }
    }
    return originalByServer(self,request,method);
}

void installHooks(P address){
    const auto& p=*profile::active;
    if(!pinsMatch(address,p.teleportPins)){status=-1;return;}
    // Partially installed hooks stay in pass-through mode.
    if(hookFunction((void*)(address+p.transmitOnEvent),(void*)onEvent,(void**)&originalEvent)||
       hookFunction((void*)(address+p.transmitBlackScreen),(void*)blackScreen,(void**)&originalBlackScreen)||
       hookFunction((void*)(address+p.transmitByServer),(void*)byServer,(void**)&originalByServer)){
        status=-2;return;
    }
    status=1;
}
}
