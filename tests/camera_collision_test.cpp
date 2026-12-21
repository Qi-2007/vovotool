#include <array>
#include <cassert>
#include <cstdio>
#include "module.cpp"

namespace {
std::array<uint8_t,0x2a0> inputState,expected;
int calls;
bool fail,nested;
void* expectedPose;
void simulateCamera(void* self,double dt,void* state,void* pose,void* extra,void* context,void* method){
    assert(self==(void*)1&&dt==0.015625&&state==inputState.data()&&pose==expectedPose);
    assert(extra==(void*)3&&context==(void*)4&&method==(void*)5);
    assert(inputState==expected);
    ++calls;
    if(nested){
        nested=false;
        cameraCollision::tick(self,dt,state,pose,extra,context,method);
        assert(inputState==expected);
    }
    if(fail)throw 1;
}
void exercise(const profile::Profile& config){
    profile::active=&config;
    const auto& l=config.layout;
    // Use the real UI stack reader with each region's layout.
    alignas(16) uint8_t ui[0x1000]{};
    manager=(P)ui;
    P stack=manager+0x400,items=manager+0x600,page=manager+0x800,component=manager+0xc00;
    write<P>(manager+l.managerStack,stack);
    write<P>(stack,stack+0x100);
    write<const char*>(stack+0x100+l.className,"Stack`1");
    write<P>(stack+l.stackItems,items);
    write<int>(stack+l.stackCount,1);
    write<int>(items+l.arrayLength,1);
    write<P>(items+l.arrayData,page);
    write<P>(page+l.pageComponent,component);
    write<P>(component,component+0x100);
    auto show=[&](const char* name){write<const char*>(component+0x100+l.className,name);};
    show("MonoInLevelMainPage");
    cameraCollision::originalTick=simulateCamera;
    cameraCollision::status=1;
    cameraCollision::climbReady=true;
    enabled=false;
    auto tick=[&](int mode,int skip,int event,int during,void* pose=(void*)2){
        inputState.fill(0x55);
        write<int>((P)inputState.data()+0x240,mode);
        inputState[0x291]=skip;
        inputState[0x293]=event;
        const auto before=inputState;
        expected=before;
        expected[0x291]=during;
        expectedPose=pose;
        const int count=calls+(nested?2:1);
        try{
            cameraCollision::tick((void*)1,0.015625,inputState.data(),pose,(void*)3,(void*)4,(void*)5);
            assert(!fail);
        }catch(int){assert(fail);}
        assert(calls==count&&inputState==before);
    };
    tick(0,0,0,0);
    Java_com_qi_vovotool_NativeBridge_configureCameraCollision(nullptr,nullptr,JNI_TRUE);
    tick(0,0,0,1);
    tick(0,0,1,1);
    tick(0,1,0,1);
    tick(0,2,0,2);
    tick(0,0,2,0);
    tick(0,0,0,0,nullptr);
    for(int mode:{1,2,-1,3})tick(mode,0,0,0);
    write<int>(component+l.collisionPanelState,2);
    tick(0,0,0,1); // action panel changes one frame before the camera mode
    tick(1,0,0,1);
    nested=true;tick(1,0,0,1);
    fail=true;tick(1,0,0,1);fail=false;
    Java_com_qi_vovotool_NativeBridge_configureCameraCollision(nullptr,nullptr,JNI_FALSE);
    tick(1,0,0,0);
    Java_com_qi_vovotool_NativeBridge_configureCameraCollision(nullptr,nullptr,JNI_TRUE);
    tick(1,0,1,1);
    tick(1,0,2,0);
    tick(1,2,0,2);
    tick(2,0,0,0);
    cameraCollision::climbReady=false;
    tick(1,0,0,0);
    tick(0,0,0,1);
    cameraCollision::climbReady=true;
    for(auto name:{"MonoInLevelMapPage","MonoInLevelGachaPage","MonoInLevelPhotographPage"}){
        show(name);
        tick(0,0,0,0);
        tick(1,0,0,0);
    }
    show("MonoInLevelMainPage");
    for(int action:{0,1,3,4,6,8,-1}){
        write<int>(component+l.collisionPanelState,action);
        tick(1,0,0,0);
    }
    write<int>(component+l.collisionPanelState,0);
    tick(1,0,0,0); // landing, no stale climb state
    tick(0,0,0,1);
    for(int status:{0,-1,-2}){
        cameraCollision::status=status;
        tick(0,0,0,0);
    }
    cameraCollision::status=1;
    nested=true;tick(0,0,0,1);
    fail=true;tick(0,0,0,1);fail=false;
    enabled=true;
    tick(0,0,0,1);
    Java_com_qi_vovotool_NativeBridge_configureCameraCollision(nullptr,nullptr,JNI_FALSE);
    tick(0,0,0,0);
    manager=0;
}
}
int main(){
    exercise(profile::cn);
    exercise(profile::global);
    puts("PASS: climbing/landing, camera collision modes, UI guards, forwarding, live toggle and scoped restoration");
}
