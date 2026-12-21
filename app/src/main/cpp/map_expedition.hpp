#pragma once

namespace mapExpedition {
// KHFBDBNAIDJ.JECGLLGGKGJ.AdExped in both 7.3 clients.
constexpr int expeditionReward=9;
std::atomic<bool> ready{false};
void(*originalClick)(void*,void*,void*)=nullptr;

bool matches(P context,P tip){
    return context==topUiContext()&&liveMapPage(context)&&
           classIs(tip,gameClasses().mapRewardTip)&&
           read<int>(tip+offsets().mapRewardKind,-1)==expeditionReward;
}

// The row delegate passes its owning map and reward item directly to the handler.
void click(void* self,void* tip,void* method){
    const P b=base.load();
    if(b&&ready&&expeditionVerified&&expeditionEnabled&&windowFocused&&stage>=2&&
       matches((P)self,(P)tip)){
        expeditionRequests++;
        const int64_t now=nowMs();
        if(expeditionBusy(now)){expeditionRejected++;return;}
        if(dispatchExpedition(b,now))return;
        // A declined request can still change the UI stack.
        if(!matches((P)self,(P)tip))return;
    }
    originalClick(self,tip,method);
}

void install(P address){
    ready=false;
    const auto& p=*profile::active;
    if(!expeditionVerified||!pinsMatch(address,p.mapExpeditionPins))return;
    ready=hookFunction((void*)(address+p.mapRewardClick),(void*)click,(void**)&originalClick)==0;
}
}
