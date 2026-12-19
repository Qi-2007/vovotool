#include <cassert>
#include <cstdio>
#include "module.cpp"

namespace {
// Check that the configured byte is the one read by both pinned ADRP/LDRB pairs.
void checkFlag(const profile::Profile& config,P rva,int loadIndex){
    for(const auto& pin:config.underwaterMaskPins){
        if(pin.rva!=rva)continue;
        uint32_t code[4];
        std::memcpy(code,pin.bytes,sizeof(code));
        const uint32_t page=code[0],load=code[loadIndex];
        assert((page&0x9f000000)==0x90000000&&(load&0xffc00000)==0x39400000);
        assert((page&31)==((load>>5)&31));
        int pages=(((page>>5)&0x7ffff)<<2)|((page>>29)&3);
        if(pages&0x100000)pages-=0x200000;
        assert((rva&~P(4095))+int64_t(pages)*4096+((load>>10)&4095)==config.underwaterMaskFlag);
        return;
    }
    assert(false);
}

uint8_t bytes[]={0x55,0,0xaa};
int calls,expected;
bool fail,nested;
void update(void* self,float dt,void* method){
    assert(self==bytes&&dt==0.125f&&method==&calls);
    assert(bytes[0]==0x55&&bytes[1]==expected&&bytes[2]==0xaa);
    ++calls;
    if(nested){
        nested=false;
        underwaterMask::lateTick(self,dt,method);
        assert(bytes[1]==expected);
    }
    if(fail)throw 1;
}
void exercise(const profile::Profile& config){
    checkFlag(config,config.underwaterDiveFlagRead,1);
    checkFlag(config,config.underwaterSwimFlagRead,3);
    profile::active=&config;
    base=(P)&bytes[1]-config.underwaterMaskFlag;
    underwaterMask::originalLateTick=update;
    underwaterMask::status=1;
    auto tick=[](int initial,int during){
        bytes[1]=initial;
        expected=during;
        const int count=calls+(nested?2:1);
        try{
            underwaterMask::lateTick(bytes,0.125f,&calls);
            assert(!fail);
        }catch(int){assert(fail);}
        assert(calls==count&&bytes[1]==initial);
    };
    tick(0,0);
    Java_com_qi_vovotool_NativeBridge_configureUnderwaterMask(nullptr,nullptr,JNI_TRUE);
    tick(0,1);
    tick(1,1); // Already hidden by dialogue.
    tick(2,2); // Unknown data must remain unchanged.
    nested=true;tick(0,1);
    fail=true;tick(0,1);fail=false;
    for(int status:{0,-1,-2}){
        underwaterMask::status=status;
        tick(0,0);
    }
    underwaterMask::status=1;
    Java_com_qi_vovotool_NativeBridge_configureUnderwaterMask(nullptr,nullptr,JNI_FALSE);
    tick(0,0);
    tick(1,1);
}
}
int main(){
    exercise(profile::cn);
    exercise(profile::global);
    puts("PASS: underwater mask flags, live toggle, existing dialogue, nested update and restoration");
}
