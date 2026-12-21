#pragma once
// Open the original SynthesisPage through the same named-page route as Fufu.
std::atomic<bool> craftEnabled{false},craftPending{false},craftKeyHeld{false};
std::atomic<int> craftStatus{0};
std::atomic<unsigned long> craftRequests{0},craftDispatches{0},craftOpened{0},craftRejected{0};
std::atomic<int64_t> craftRequestedAt{0};
int64_t craftLastDispatch=0,craftAwaitUntil=0;

P topUiContext(int* depth=nullptr,int belowTop=0){
    const P stack=read<P>(manager+offsets().managerStack);
    if(!classIs(stack,"Stack`1"))return 0;
    const P items=read<P>(stack+offsets().stackItems);
    const int count=read<int>(stack+offsets().stackCount),capacity=read<int>(items+offsets().arrayLength);
    if(belowTop<0||count<=belowTop||count>32||capacity<count||capacity>128)return 0;
    if(depth)*depth=count;
    return read<P>(items+offsets().arrayData+(count-1-belowTop)*sizeof(P));
}
P liveMapPage(P context){
    const auto& l=offsets();
    if(!classIs(context,gameClasses().worldMap)||read<int>(context+l.pageLoaded)!=3)return 0;
    const P page=read<P>(context+l.pageComponent);
    if(!classIs(page,"MonoInLevelMapPage")||page!=read<P>(context+l.worldMapPage)||
       !read<P>(page+l.nativeObject))return 0;
    return page;
}
int effectiveCursor(int raw){
    if(raw!=-1)return raw;
    int depth=0;
    // Subpages sometimes inherit the world cursor. Feed the same UI state
    // to pointer capture and the map/menu mouse handler.
    return topUiContext(&depth)&&depth>1?1000:raw;
}
bool pageTextEquals(const char16_t* expected,const char* name){
    while(*expected&&*name&&*expected==static_cast<unsigned char>(*name)){expected++;name++;}
    return !*expected&&!*name;
}
bool contextPageIs(P context,const char16_t* expected){
    if(!context)return false;
    const P component=read<P>(context+offsets().pageComponent);
    if(component){
        if(pageTextEquals(expected,"InLevelMainPage"))return classIs(component,"MonoInLevelMainPage");
        if(pageTextEquals(expected,"InLevelMapPage"))return classIs(component,"MonoInLevelMapPage");
        if(pageTextEquals(expected,"SynthesisPage"))return classIs(component,"MonoSynthesisPage");
        if(pageTextEquals(expected,"ExplorationPage"))return classIs(component,"MonoExplorePage");
    }
    return false;
}
void requestCrafting(){
    craftRequests++;
    if(craftPending||nowMs()-craftRequestedAt.load()<800)return;
    craftRequestedAt=nowMs();craftStatus=1;craftPending=true;
}
// Both entry points dispatch on the game thread. Only the keyboard path
// queues a request and requires the focused, playable world HUD.
bool craftBusy(int64_t now){
    return craftAwaitUntil||(craftLastDispatch&&now-craftLastDispatch<1200);
}
bool dispatchCrafting(P b,int64_t now){
    auto makeString=reinterpret_cast<void*(*)(void*,const char16_t*,void*)>(b+profile::active->stringFromUtf16);
    void* page=makeString(nullptr,u"SynthesisPage",nullptr);
    if(!page){craftStatus=-2;craftRejected++;return false;}
    using OpenPage=bool(*)(void*,void*,void*,void*,void*);
    craftLastDispatch=now;craftDispatches++;
    bool accepted=reinterpret_cast<OpenPage>(b+profile::active->openPageByName)(page,nullptr,nullptr,nullptr,nullptr);
    if(accepted){craftStatus=2;craftAwaitUntil=now+8000;}
    else {craftStatus=-2;craftRejected++;log("Native page dispatcher declined the synthesis request");}
    return accepted;
}
void updateCrafting(P b){
    if(craftAwaitUntil){
        if(contextPageIs(topUiContext(),u"SynthesisPage")){
            craftAwaitUntil=0;craftStatus=3;craftOpened++;log("Portable SynthesisPage opened through the native page dispatcher");
        }else if(nowMs()>craftAwaitUntil){craftAwaitUntil=0;craftStatus=-3;craftRejected++;}
    }
    if(!craftPending.exchange(false))return;
    const int64_t now=nowMs();
    if(!craftEnabled||!enabled||!windowFocused||stage!=2||cursor!=-1||
       !contextPageIs(topUiContext(),u"InLevelMainPage")||now-craftRequestedAt.load()>1500||
       craftBusy(now)){
        craftStatus=-1;craftRejected++;log("Portable synthesis request refused outside the focused main page");return;
    }
    dispatchCrafting(b,now);
}
