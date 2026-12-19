#pragma once

namespace mapResin {
constexpr uint32_t condensedResin=220007;
std::atomic<bool> ready{false};
void(*originalClick)(void*,void*)=nullptr;

// The map assigns a default click listener to its MonoShopMaterial. Other
// pages share that listener, so match the live container instance as well.
bool matches(P b,P context,P listener){
    const auto& l=offsets();
    const auto& c=gameClasses();
    if(!classIs(listener,c.materialClick)||read<P>(listener+l.materialClickAction,~P(0))||
       read<uint8_t>(listener+l.materialClickMode,1)!=0)return false;
    const P material=read<P>(listener+l.materialClickOwner);
    if(!classIs(material,"MonoShopMaterial")||!read<P>(material+l.nativeObject)||
       read<uint32_t>(material+l.shopMaterialId)!=condensedResin)return false;

    if(!classIs(context,c.worldMap)||read<int>(context+l.pageLoaded)!=3)return false;
    const P page=read<P>(context+l.pageComponent);
    if(!classIs(page,"MonoInLevelMapPage")||page!=read<P>(context+l.worldMapPage)||
       !read<P>(page+l.nativeObject))return false;
    const P container=read<P>(page+l.mapCondensedResin);
    if(!classIs(container,"MonoUIContainer")||!read<P>(container+l.nativeObject))return false;
    const P instance=read<P>(container+l.containerInstance);
    if(!classIs(instance,"GameObject")||!read<P>(instance+l.nativeObject))return false;
    using GameObject=P(*)(void*,void*);
    auto gameObject=reinterpret_cast<GameObject>(b+profile::active->componentGameObject);
    return gameObject((void*)material,nullptr)==instance;
}

void click(void* self,void* method){
    const P b=base.load();
    if(b&&ready&&craftVerified&&craftEnabled&&windowFocused&&stage>=2){
        const P context=topUiContext();
        if(matches(b,context,(P)self)){
            craftRequests++;
            const int64_t now=nowMs();
            // Never open the item tooltip on a second tap during a transition.
            if(craftBusy(now)){craftRejected++;return;}
            if(dispatchCrafting(b,now))return;
            // If opening failed, only forward the click to a still-live map.
            if(context!=topUiContext()||!matches(b,context,(P)self))return;
        }
    }
    originalClick(self,method);
}

void install(P address){
    ready=false;
    const auto& p=*profile::active;
    if(!craftVerified||!pinsMatch(address,p.mapResinPins))return;
    ready=hookFunction((void*)(address+p.mapResinClick),(void*)click,(void**)&originalClick)==0;
}
}
