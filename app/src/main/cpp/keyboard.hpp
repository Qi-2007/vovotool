#pragma once

bool escapeRouteHook(void* self,void* method){
    const P caller=reinterpret_cast<P>(__builtin_return_address(0));
    // Only the main-page Cancel action's branch uses the shared in-game Back path.
    // Other callers retain the actual controller-mode result and its side effects.
    if(enabled&&stage==2&&windowFocused&&inputMode==2&&reinterpret_cast<P>(self)==input&&
       caller==base.load()+profile::active->escapeRouteCall+4){
        escapeDispatches++;
        log("Escape action routed to the original in-game Back handler");
        return true;
    }
    return originalEscapeRoute(self,method);
}

void keyboardHook(void* self,void* data,void* method){
    originalKeyboard(self,data,method);
    if(!enabled||!applied||reinterpret_cast<P>(self)!=keyboardSource)return;
    P keys=read<P>(reinterpret_cast<P>(data)+offsets().inputButtons),map=read<P>(keyboard+offsets().keyboardMap);
    if(!classIs(keys,"Boolean[]")||!classIs(map,"Int32[]"))return;
    int count=read<int>(keys+offsets().arrayLength),length=read<int>(map+offsets().arrayLength);
    if(count!=132||length<=271||length>512)return;
    std::lock_guard<std::mutex> guard(keyMutex);
    if(!windowFocused){heldKeys=pendingKeys=0;}
    const unsigned pressed=heldKeys|pendingKeys;
    pendingKeys=0;
    for(unsigned n=0;n<3;n++){
        int index=read<int>(map+offsets().arrayData+specialKeyCodes[n]*4,-1);
        if(index>=0&&index<count)write<uint8_t>(keys+offsets().arrayData+index,(pressed>>n)&1);
    }
    keyboardFrames++;
}
