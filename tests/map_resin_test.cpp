#include <cassert>
#include <cstdio>
#include <vector>
#include "module.cpp"

namespace {
P listener,material,instance,stack;
int originalCalls,opens;
bool accept,failString,leaveMap;
void* const metadata=(void*)0x1234;
void original(void* self,void* method){
    assert((P)self==listener&&method==metadata);
    originalCalls++;
}
P objectFor(void* self,void* method){
    assert((P)self==material&&!method);
    return instance;
}
void* makeString(void* self,const char16_t* name,void* method){
    assert(!self&&!method&&pageTextEquals(name,"SynthesisPage"));
    return failString?nullptr:(void*)0x3456;
}
bool openPage(void* name,void* a,void* b,void* c,void* method){
    assert(name==(void*)0x3456&&!a&&!b&&!c&&!method);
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
    config.componentGameObject=(P)objectFor-b;
    config.stringFromUtf16=(P)makeString-b;
    config.openPageByName=(P)openPage-b;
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
    P container=object(page+l.mapCondensedResin,"MonoUIContainer");
    instance=object(container+l.containerInstance,"GameObject");
    listener=object(0,config.classes.materialClick);
    material=object(listener+l.materialClickOwner,"MonoShopMaterial");
    write<uint32_t>(material+l.shopMaterialId,220007);
    P overlay=object(items+l.arrayData+2*sizeof(P),"Context");
    object(overlay+l.pageComponent,"MonoSynthesisPage");
    // A zero inventory count must not prevent opening the page.
    write<uint32_t>(material+l.shopMaterialId+4,0);
    craftVerified=true;mapResin::ready=true;mapResin::originalClick=original;
    craftEnabled=false;windowFocused=true;stage=4;enabled=false;cursor=1000;
    craftPending=false;craftLastDispatch=craftAwaitUntil=0;
    craftStatus=0;craftRequests=craftOpened=craftRejected=craftDispatches=0;
    originalCalls=opens=0;accept=true;failString=leaveMap=false;
    auto click=[](){mapResin::click((void*)listener,metadata);};
    auto passthrough=[&](){
        const int count=originalCalls,dispatched=opens;
        click();
        assert(originalCalls==count+1&&opens==dispatched);
    };
    passthrough();
    Java_com_qi_vovotool_NativeBridge_configureCraft(nullptr,nullptr,JNI_TRUE);
    mapResin::ready=false;passthrough();mapResin::ready=true;
    craftVerified=false;passthrough();craftVerified=true;
    windowFocused=false;passthrough();windowFocused=true;
    stage=1;passthrough();stage=4;
    write<int>(stack+l.stackCount,1);passthrough();
    write<int>(stack+l.stackCount,3);passthrough();
    write<int>(stack+l.stackCount,2);
    write<int>(map+l.pageLoaded,2);passthrough();write<int>(map+l.pageLoaded,3);
    write<P>(map+l.worldMapPage,0);passthrough();write<P>(map+l.worldMapPage,page);
    write<P>(listener+l.materialClickAction,1);passthrough();write<P>(listener+l.materialClickAction,0);
    write<uint8_t>(listener+l.materialClickMode,1);passthrough();write<uint8_t>(listener+l.materialClickMode,0);
    write<uint32_t>(material+l.shopMaterialId,106);passthrough();
    write<uint32_t>(material+l.shopMaterialId,220007);
    write<P>(container+l.containerInstance,object(0,"GameObject"));passthrough();
    write<P>(container+l.containerInstance,instance);
    write<P>(material+l.nativeObject,0);passthrough();write<P>(material+l.nativeObject,123);
    assert(!craftRequests&&!craftPending);

    int before=originalCalls;
    click();click();
    assert(opens==1&&originalCalls==before&&craftAwaitUntil&&craftStatus==2);
    assert(craftRequests==2&&craftDispatches==1&&craftRejected==1&&!craftPending);
    write<int>(stack+l.stackCount,3);updateCrafting(b);
    assert(craftStatus==3&&craftOpened==1&&!craftAwaitUntil);
    write<int>(stack+l.stackCount,2);click();
    assert(opens==1&&originalCalls==before);
    craftLastDispatch=0;failString=true;passthrough();failString=false;
    accept=false;click();
    assert(originalCalls==before+2&&opens==2&&craftStatus==-2&&!craftAwaitUntil);
    craftLastDispatch=0;leaveMap=true;click();
    assert(originalCalls==before+2&&opens==3);
    write<int>(stack+l.stackCount,2);
    leaveMap=false;accept=true;enabled=true;stage=2;craftLastDispatch=0;
    click();assert(opens==4&&craftAwaitUntil);
    craftAwaitUntil=nowMs()-1;updateCrafting(b);
    assert(!craftAwaitUntil&&craftStatus==-3);
    // The shortcut still requires a playable HUD, even when map clicks work.
    craftLastDispatch=0;craftRequestedAt=0;requestCrafting();updateCrafting(b);
    assert(opens==4&&craftStatus==-1&&!craftPending);
    write<int>(stack+l.stackCount,1);cursor=-1;mapResin::ready=false;
    craftRequestedAt=0;requestCrafting();updateCrafting(b);
    assert(opens==5&&craftStatus==2&&craftAwaitUntil);
}
}
int main(){
    exercise(profile::cn);
    exercise(profile::global);
    puts("PASS: map condensed resin identity, touch/PC, zero count, fallback, double tap and shortcut isolation");
}
