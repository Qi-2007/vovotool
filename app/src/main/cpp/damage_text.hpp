#pragma once
#include <atomic>

namespace damageText {
std::atomic<bool> hidden{false};
std::atomic<int> status{0};

// MonoParticleDamageTextContainer.ShowOneDamageText in both 7.3 ARM64 builds.
// Vector3 is passed by value in s1-s3. The last two bools occupy stack slots.
struct Vector3 { float x,y,z; };
using ShowOne=void(*)(void*,int,int,int,float,void*,Vector3,void*,int,bool,float,bool,bool,float);
ShowOne original=nullptr;

void showOne(void* self,int element,int style,int type,float amount,void* text,Vector3 position,
             void* entity,int reaction,bool flagA,float paramA,bool flagB,bool flagC,float paramB){
    if(hidden&&status==1)return;
    original(self,element,style,type,amount,text,position,entity,reaction,flagA,paramA,flagB,flagC,paramB);
}

void install(P address){
    const auto& p=*profile::active;
    if(!pinsMatch(address,p.damageTextPins)){status=-1;return;}
    if(hookFunction((void*)(address+p.showOneDamageText),(void*)showOne,(void**)&original)){
        status=-2;
        return;
    }
    status=1;
}
}
