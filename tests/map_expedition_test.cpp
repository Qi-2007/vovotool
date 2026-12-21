#include <cassert>
#include <cstdio>
#include <vector>
#include "module.cpp"

namespace {
P stack,owner,item;
int originalCalls,opens;
bool accept,leaveMap;
void* const metadata=(void*)0x1234;
void original(void* self,void* tip,void* method){
    assert((P)self==owner&&(P)tip==item&&method==metadata);
    originalCalls++;
}
bool openPage(void* action,void* area){
    assert(!action&&!area);
    opens++;
    if(leaveMap)write<int>(stack+offsets().stackCount,0);
    return accept;
}
void exercise(profile::Profile config){
    profile::active=&config;
    const auto& l=config.layout;
    std::vector<uint8_t> memory(0x10000);
    const P b=(P)memory.data();
    base=b;
    config.openExpedition=(P)openPage-b;
    P next=b+0x100;
    auto object=[&](P slot,const char* name){
        P obj=next;next+=0x800;
        if(slot)write<P>(slot,obj);
        write<P>(obj,obj+0x600);
        write<const char*>(obj+0x600+l.className,name);
        write<P>(obj+l.nativeObject,obj+0x700);
        return obj;
    };
    manager=object(0,config.classes.manager);
    stack=object(manager+l.managerStack,"Stack`1");
    P items=object(stack+l.stackItems,"Context[]");
    write<int>(items+l.arrayLength,3);
    write<int>(stack+l.stackCount,2);
    P hud=object(items+l.arrayData,config.classes.mainPage);
    object(hud+l.pageComponent,"MonoInLevelMainPage");
    P map=object(items+l.arrayData+sizeof(P),config.classes.worldMap);
    write<int>(map+l.pageLoaded,3);
    P page=object(map+l.pageComponent,"MonoInLevelMapPage");
    write<P>(map+l.worldMapPage,page);
    P overlay=object(items+l.arrayData+2*sizeof(P),"Context");
    object(overlay+l.pageComponent,"MonoExplorePage");
    owner=map;
    const P reward=object(0,"MONGOKGDGJO");
    item=reward;
    write<int>(reward+0x2c,9);
    expeditionVerified=true;mapExpedition::ready=true;mapExpedition::originalClick=original;
    expeditionEnabled=false;windowFocused=true;stage=4;enabled=false;cursor=1000;
    expeditionPending=false;expeditionLastDispatch=expeditionAwaitUntil=0;
    expeditionStatus=0;expeditionRequests=expeditionOpened=expeditionRejected=expeditionDispatches=0;
    originalCalls=opens=0;accept=true;leaveMap=false;
    auto click=[](){mapExpedition::click((void*)owner,(void*)item,metadata);};
    auto passthrough=[&](){
        const int count=originalCalls,dispatched=opens;
        click();
        assert(originalCalls==count+1&&opens==dispatched);
    };
    passthrough();
    Java_com_qi_vovotool_NativeBridge_configureExpedition(nullptr,nullptr,JNI_TRUE);
    mapExpedition::ready=false;passthrough();mapExpedition::ready=true;
    expeditionVerified=false;passthrough();expeditionVerified=true;
    windowFocused=false;passthrough();windowFocused=true;
    stage=1;passthrough();stage=4;
    owner=hud;passthrough();owner=map;
    write<int>(stack+l.stackCount,3);passthrough();write<int>(stack+l.stackCount,2);
    write<int>(map+l.pageLoaded,2);passthrough();write<int>(map+l.pageLoaded,3);
    write<P>(map+l.worldMapPage,0);passthrough();write<P>(map+l.worldMapPage,page);
    write<P>(page+l.nativeObject,0);passthrough();write<P>(page+l.nativeObject,123);
    item=0;passthrough();
    item=object(0,"OtherTip");write<int>(item+0x2c,9);passthrough();
    item=reward;
    for(int kind:{0,5,7,8,10,18,42,58}){
        write<int>(item+0x2c,kind);
        passthrough();
    }
    assert(!expeditionRequests&&!expeditionPending);
    write<int>(item+0x2c,9);
    int before=originalCalls;
    click();click();
    assert(opens==1&&originalCalls==before&&expeditionAwaitUntil&&expeditionStatus==2);
    assert(expeditionRequests==2&&expeditionDispatches==1&&expeditionRejected==1&&!expeditionPending);
    write<int>(item+0x2c,10);passthrough();write<int>(item+0x2c,9);
    write<int>(stack+l.stackCount,3);updateExpedition(b);
    assert(expeditionStatus==3&&expeditionOpened==1&&!expeditionAwaitUntil);
    write<int>(stack+l.stackCount,2);click();
    assert(opens==1&&originalCalls==before+1);
    expeditionLastDispatch=0;craftAwaitUntil=nowMs()+1000;click();craftAwaitUntil=0;
    assert(opens==1&&originalCalls==before+1);
    accept=false;click();
    assert(originalCalls==before+2&&opens==2&&expeditionStatus==-2&&!expeditionAwaitUntil);
    expeditionLastDispatch=0;leaveMap=true;click();
    assert(originalCalls==before+2&&opens==3);
    write<int>(stack+l.stackCount,2);
    leaveMap=false;accept=true;enabled=true;stage=2;expeditionLastDispatch=0;
    click();assert(opens==4&&expeditionAwaitUntil);
    expeditionAwaitUntil=nowMs()-1;updateExpedition(b);
    assert(!expeditionAwaitUntil&&expeditionStatus==-3);
    expeditionLastDispatch=0;expeditionRequestedAt=0;requestExpedition();updateExpedition(b);
    assert(opens==4&&expeditionStatus==-1&&!expeditionPending);
    write<int>(stack+l.stackCount,1);cursor=-1;mapExpedition::ready=false;
    expeditionRequestedAt=0;requestExpedition();updateExpedition(b);
    assert(opens==5&&expeditionStatus==2&&expeditionAwaitUntil);
}
}
int main(){
    exercise(profile::cn);
    exercise(profile::global);
    puts("PASS: map expedition reward, other tips, touch/PC, fallback, double tap and shortcut isolation");
}
