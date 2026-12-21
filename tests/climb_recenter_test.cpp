// Exercise the real HUD stack and unboxed FollowRotateParallel arguments.
#include <array>
#include <cassert>
#include <cstdio>
#include "module.cpp"

namespace {
std::array<uint8_t,0x600> state,expected;
int calls;
bool fail;
void* expectedPose;
void follow(void* self,double dt,void* data,void* pose,void* method){
    assert(self==(void*)1&&dt==0.03125&&data==state.data()&&pose==expectedPose&&method==(void*)3);
    assert(state==expected);
    calls++;
    if(fail)throw 1;
}
void exercise(const profile::Profile& config){
    profile::active=&config;
    const auto& l=config.layout;
    alignas(16) uint8_t ui[0x1000]{};
    manager=(P)ui;
    const P stack=manager+0x400,items=manager+0x600,page=manager+0x800,hud=manager+0xc00;
    write<P>(manager+l.managerStack,stack);
    write<P>(stack,stack+0x100);
    write<const char*>(stack+0x100+l.className,"Stack`1");
    write<P>(stack+l.stackItems,items);
    write<int>(stack+l.stackCount,1);
    write<int>(items+l.arrayLength,1);
    write<P>(items+l.arrayData,page);
    write<P>(page+l.pageComponent,hud);
    write<P>(hud,hud+0x100);
    const auto show=[&](const char* name){write<const char*>(hud+0x100+l.className,name);};
    show("MonoInLevelMainPage");
    climbRecenter::originalTick=follow;
    climbRecenter::status=1;
    const auto toggle=[](bool on){
        Java_com_qi_vovotool_NativeBridge_configureClimbRecenter(nullptr,nullptr,on);
    };
    auto run=[&](int mode,int action,int input,int during,void* pose=(void*)2){
        state.fill(0);
        write<int>(hud+0x2c8,action);
        write<int>((P)state.data()+0x13c,mode);
        write<int>((P)state.data()+0x140,0);
        write<float>((P)state.data()+0x51c,1.5f);
        state[0x4ff]=input;
        expectedPose=pose;
        const auto saved=state;
        expected=saved;
        expected[0x4ff]=during;
        const int before=calls;
        try{
            climbRecenter::tick((void*)1,0.03125,state.data(),pose,(void*)3);
            assert(!fail);
        }catch(int){assert(fail);}
        assert(state==saved&&calls==before+1);
    };
    toggle(false);
    cameraCollision::disabled=true;
    run(1,2,0,0);
    toggle(true);
    cameraCollision::disabled=false;
    run(0,2,0,0);
    run(1,2,0,1);
    run(1,2,1,1);
    run(1,2,2,2);
    run(1,2,0,0,nullptr);
    run(2,2,0,0);
    for(int a:{-1,0,1,3,4,6,8})run(1,a,0,0);
    show("MonoInLevelMapPage");run(1,2,0,0);
    show("MonoInLevelMainPage");
    climbRecenter::status=-1;run(1,2,0,0);climbRecenter::status=1;
    cameraCollision::disabled=true;
    fail=true;run(1,2,0,1);fail=false;
    toggle(false);run(1,2,0,0);
    assert(cameraCollision::disabled);
    manager=0;
}
}
int main(){
    exercise(profile::cn);exercise(profile::global);
    puts("PASS: independent climb recenter, HUD and camera guards, input, landing and restoration");
}
