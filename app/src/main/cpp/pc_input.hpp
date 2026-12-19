#pragma once

bool ready(P b){
    P root=read<P>(b+profile::active->singletonRoot);
    if(!root)return false;
    P m=read<P>(root+offsets().rootManager),i=read<P>(root+offsets().rootInput),v=read<P>(root+offsets().rootConfig),objA=read<P>(root+offsets().rootSources);
    if(!classIs(m,gameClasses().manager)||!classIs(i,gameClasses().input)||!classIs(v,"ConfigVars")||!objA)return false;
    P p=read<P>(v+offsets().configPlatform),bind=read<P>(i+offsets().inputBinding),k=read<P>(root+offsets().rootKeyboard),mou=read<P>(objA+offsets().sourcesMouse);
    if(!classIs(p,"PlatformVars")||!classIs(bind,gameClasses().binding)||!classIs(k,"Keyboard")||!classIs(mou,"Mouse"))return false;
    P source=read<P>(mou+offsets().mouseSource),keys=read<P>(k+offsets().keyboardSource);
    if(!classIs(source,"UnityUnifiedMouseSource")||!classIs(keys,"UnityUnifiedKeyboardSource")||!classIs(read<P>(bind+offsets().bindingPlayer),"Player"))return false;
    manager=m;input=i;binding=bind;platform=p;keyboard=k;mouse=mou;mouseSource=source;keyboardSource=keys;return true;
}
void apply(P b){
    if(!applied&&nowMs()<inputApplyRetryAt)return;
    applyCalls++;
    if(!applied){
        if(!inputBaselineSaved){
            baseline={read<int>(manager+offsets().device),read<int>(input+offsets().inputMode),read<uint8_t>(platform+offsets().disableKeyboard),read<uint8_t>(platform+offsets().disableMouse),read<uint8_t>(keyboard+offsets().controllerEnabled),read<uint8_t>(mouse+offsets().controllerEnabled)};
            inputBaselineSaved=true;
        }
        // A main page created for mobile retains its controls and cursor policy
        // if we only change device/mode fields. Explicit activation in-world
        // must use the complete native transition before locking PC mode.
        if(contextPageIs(topUiContext(),u"InLevelMainPage")){
            if(!originalModeSwitch((void*)input,1,2,nullptr)){
                inputApplyRetryAt=nowMs()+1000;stage=1;log("Waiting for native in-world PC transition");return;
            }
            if(!ready(b)){stage=1;return;}
            log("Explicit in-world PC activation completed through native UI transition");
        }
    }
    write<uint8_t>(platform+offsets().disableKeyboard,0);write<uint8_t>(platform+offsets().disableMouse,0);
    auto setController=reinterpret_cast<ControllerSetter>(b+profile::active->setController);
    setController(reinterpret_cast<void*>(keyboard),true,nullptr);
    setController(reinterpret_cast<void*>(mouse),true,nullptr);
    originalDeviceSetter(reinterpret_cast<void*>(manager),1,true,nullptr);
    write<int>(input+offsets().inputMode,2);
    reinterpret_cast<MapsSetter>(b+profile::active->selectMaps)(reinterpret_cast<void*>(binding),2,nullptr);
    applied=true;stage=2;log("PC UI and Rewired keyboard/mouse rule set applied");
}
void restore(P b){
    if(!applied)return;
    write<int>(input+offsets().inputMode,baseline.mode);
    reinterpret_cast<MapsSetter>(b+profile::active->selectMaps)(reinterpret_cast<void*>(binding),baseline.mode,nullptr);
    originalDeviceSetter(reinterpret_cast<void*>(manager),baseline.device,true,nullptr);
    reinterpret_cast<ControllerSetter>(b+profile::active->setController)(reinterpret_cast<void*>(keyboard),baseline.keyboard!=0,nullptr);
    reinterpret_cast<ControllerSetter>(b+profile::active->setController)(reinterpret_cast<void*>(mouse),baseline.mouse!=0,nullptr);
    write<uint8_t>(platform+offsets().disableKeyboard,baseline.disableKeyboard);write<uint8_t>(platform+offsets().disableMouse,baseline.disableMouse);
    restoreLookFactors();applied=false;inputBaselineSaved=false;inputApplyRetryAt=0;stage=3;captured=false;log("Runtime input baseline restored");
}
