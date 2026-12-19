#pragma once
#include <atomic>
// EnviroSky funnels every fog update through one function that copies the
// active fog mode into the global RenderSettings data, uploads the fog
// keywords/constants, then applies Enviro's custom fog parameters. While fog is
// disabled we keep the RenderSettings fog flag cleared for the upload so the
// renderer takes its fog-off defaults, and skip the Enviro fog pass entirely.
std::atomic<bool> fogDisabled{false};
std::atomic<int> fogStatus{0};
std::atomic<unsigned long> fogCalls{0},fogCleared{0};
void(*originalFogUpdate)(void*,void*)=nullptr;
void(*fogUploadSettings)(void*)=nullptr;
void fogUpdateHook(void* self,void* method){
    fogCalls++;
    const P address=base.load();
    if(fogStatus==1&&fogDisabled&&self&&address){
        const P settings=read<P>(address+profile::active->fogSettingsSlot);
        if(settings){
            const uint8_t flag=read<uint8_t>(settings+offsets().fogRenderFlag);
            write<uint8_t>(settings+offsets().fogRenderFlag,0);
            write<uint32_t>(settings+offsets().fogMode,0);
            if(fogUploadSettings)fogUploadSettings((void*)settings);
            write<uint8_t>(settings+offsets().fogRenderFlag,flag);
            fogCleared++;
            return;
        }
    }
    originalFogUpdate(self,method);
}
void installFog(P address){
    const auto& p=*profile::active;
    if(!p.fogUpdate||!p.fogUpload){fogStatus=-1;return;}
    for(const auto& pin:p.fogPins){unsigned char bytes[16]{};
        if(!readMemory(address+pin.rva,bytes,16)||std::memcmp(bytes,pin.bytes,16)){fogStatus=-1;return;}}
    fogUploadSettings=reinterpret_cast<void(*)(void*)>(address+p.fogUpload);
    if(hookFunction((void*)(address+p.fogUpdate),(void*)fogUpdateHook,(void**)&originalFogUpdate)){
        fogStatus=-2;return;
    }
    fogStatus=1;
}
