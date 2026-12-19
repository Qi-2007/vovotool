#include <cassert>
#include <cstdio>
#include <limits>
#include "module.cpp"

namespace {
P clockObject,action;
int calls,callbacks;
bool fail;
float observed;
float simulateTick(void* self,void* method){
    assert((P)self==clockObject&&method==&calls);
    calls++;
    const auto& l=offsets();
    observed=read<float>(clockObject+l.clockElapsed);
    if(fail)throw 1;
    // Mirror the completion branch: only the game consumes the callback and
    // resets the clock. All other calls leave the stored progress untouched.
    if(observed>=read<float>(clockObject+l.clockDuration)&&read<P>(clockObject+l.clockCallback)){
        callbacks++;
        write<P>(clockObject+l.clockCallback,0);
        write<int>(clockObject+l.clockState,0);
        write<float>(clockObject+l.clockElapsed,0.f);
        write<float>(clockObject+l.clockDuration,0.f);
        return 0.f;
    }
    return 0.25f;
}
void exercise(const profile::Profile& config){
    profile::active=&config;
    const auto& l=offsets();
    const auto& c=gameClasses();
    alignas(16) uint8_t bytes[0x2000]{};
    clockObject=(P)bytes;
    action=clockObject+0x400;
    P page=clockObject+0x800,view=clockObject+0xc00,closure=clockObject+0x1000;
    auto identify=[&](P object,const char* name){
        write<P>(object,object+0x300);
        write<const char*>(object+0x300+l.className,name);
    };
    identify(clockObject,"LevelTimeManager");
    identify(page,c.clockPage);
    identify(action,"Action");
    identify(view,"MonoInLevelClockPage");
    write<P>(page+l.clockView,view);
    write<int>(page+l.pageLoaded,3);
    write<uint8_t>(page+l.clockAdjusting,1);
    write<P>(action+l.clockCallbackOwner,page);
    clockSpeedup::originalTick=simulateTick;
    clockSpeedup::status=1;
    clockSpeedup::completed=0;
    enabled=false;
    windowFocused=true;
    auto prepare=[&](float duration){
        write<int>(clockObject+l.clockState,1);
        write<P>(clockObject+l.clockCallback,action);
        write<float>(clockObject+l.clockElapsed,0.5f);
        write<float>(clockObject+l.clockDuration,duration);
    };
    auto tick=[&](){return clockSpeedup::targetTick((void*)clockObject,&calls);};
    auto normal=[&](){
        const int before=calls,count=callbacks;
        assert(tick()==0.25f&&calls==before+1&&observed==0.5f&&callbacks==count);
        assert(read<float>(clockObject+l.clockElapsed)==0.5f);
    };
    auto fast=[&](float duration){
        prepare(duration);
        const int before=calls,count=callbacks,total=clockSpeedup::completed;
        assert(tick()==0.f&&calls==before+1&&observed==duration&&callbacks==count+1);
        assert(clockSpeedup::completed==total+1&&read<float>(clockObject+l.clockElapsed)==0.f);
        assert(!read<P>(clockObject+l.clockCallback)&&read<int>(clockObject+l.clockState)==0);
        assert(tick()==0.25f&&callbacks==count+1&&clockSpeedup::completed==total+1);
    };
    prepare(8.f);normal();
    Java_com_qi_vovotool_NativeBridge_configureClockSpeedup(nullptr,nullptr,JNI_TRUE);
    windowFocused=false;normal();windowFocused=true;
    for(int state:{0,-1,-2}){clockSpeedup::status=state;normal();}
    clockSpeedup::status=1;
    write<int>(clockObject+l.clockState,0);normal();
    write<P>(clockObject+l.clockCallback,0);write<int>(clockObject+l.clockState,1);normal();
    prepare(8.f);
    identify(page,"QuestPage");normal();identify(page,c.clockPage);
    identify(view,"OtherView");normal();identify(view,"MonoInLevelClockPage");
    write<int>(page+l.pageLoaded,2);normal();write<int>(page+l.pageLoaded,3);
    write<uint8_t>(page+l.clockClosing,1);normal();write<uint8_t>(page+l.clockClosing,0);
    write<uint8_t>(page+l.clockAdjusting,0);normal();write<uint8_t>(page+l.clockAdjusting,1);
    write<uint8_t>(view+l.clockCanUse,1);normal();write<uint8_t>(view+l.clockCanUse,0);
    prepare(std::numeric_limits<float>::infinity());normal();
    prepare(std::numeric_limits<float>::quiet_NaN());normal();
    prepare(8.f);fail=true;
    try{tick();assert(false);}catch(int){assert(observed==8.f);}
    fail=false;
    assert(read<float>(clockObject+l.clockElapsed)==0.5f&&clockSpeedup::completed==0);
    fast(8.f);
    write<P>(action+l.clockCallbackOwner,closure);
    identify(closure,c.clockStampCallback);
    prepare(12.f);normal();
    write<P>(closure+l.clockStampPage,page);
    fast(48.f);
    identify(closure,c.clockHourCallback);
    write<P>(closure+l.clockHourPage,page);
    fast(23.5f);
    Java_com_qi_vovotool_NativeBridge_configureClockSpeedup(nullptr,nullptr,JNI_FALSE);
    prepare(12.f);normal();
}
}
int main(){
    exercise(profile::cn);
    exercise(profile::global);
    puts("PASS: clock speedup, native completion, camera callbacks, invalid states, toggles and restoration");
}
