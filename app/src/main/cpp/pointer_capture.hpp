#pragma once

void mouseHook(void* self,void* data,void* method){
    originalMouse(self,data,method);
    if(!enabled||!applied||reinterpret_cast<P>(self)!=mouseSource)return;
    const P axes=read<P>(reinterpret_cast<P>(data)+offsets().inputAxes);
    if(!classIs(axes,"Single[]")||read<int>(axes+offsets().arrayLength)!=4)return;
    mouseFrames++;
    float values[4]{};if(!readMemory(axes+offsets().arrayData,values,sizeof(values)))return;
    if(captureEnabled&&captured&&windowFocused&&cursor==-1){
        std::lock_guard<std::mutex> guard(inputMutex);
        values[0]=relativeX;values[1]=relativeY;values[2]=scrollY;values[3]=scrollX;
        relativeX=relativeY=scrollY=scrollX=0;
        P buttonsArray=read<P>(reinterpret_cast<P>(data)+offsets().inputButtons);
        if(classIs(buttonsArray,"Boolean[]")&&read<int>(buttonsArray+offsets().arrayLength)==7){
            const unsigned current=buttons|pendingButtons;pendingButtons=0;
            for(unsigned n=0;n<7;n++)write<uint8_t>(buttonsArray+offsets().arrayData+n,(current>>n)&1);
        }
        write<float>(axes+offsets().arrayData+2*sizeof(float),values[2]);write<float>(axes+offsets().arrayData+3*sizeof(float),values[3]);
    }else if(nowMs()<suppressUntil){values[0]=values[1]=0;}
    const float scale=mouseScale.load();
    for(unsigned n=0;n<2;n++)if(std::isfinite(values[n]))write<float>(axes+offsets().arrayData+n*4,values[n]*scale);
}
