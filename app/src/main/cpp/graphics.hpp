#pragma once
#include <vulkan/vulkan.h>
#include <dlfcn.h>
#include <algorithm>
#include <unordered_map>
#include <vector>
#include "render_probe.hpp"

// Settings are frozen before the first graphics call; resources in one process
// must agree on their dimensions. The provider retains changes for next launch.
struct GraphicsConfig {
    bool active=false,resolution=false,effects=false;
    int width=0,height=0,nativeWidth=0,nativeHeight=0,fps=0,vegetation=100,path=3;
    bool operator==(const GraphicsConfig& o)const {
        return active==o.active&&resolution==o.resolution&&effects==o.effects&&width==o.width&&height==o.height&&
            nativeWidth==o.nativeWidth&&nativeHeight==o.nativeHeight&&fps==o.fps&&vegetation==o.vegetation&&path==o.path;
    }
};
std::mutex graphicsMutex;
GraphicsConfig graphicsRequested,graphicsApplied;
bool graphicsConfigured=false,graphicsFrozen=false;
std::atomic<bool> graphicsVerified{false};
std::atomic<bool> photoReady{false};
std::atomic<int> graphicsHooks{0},graphicsError{0},graphicsFps{0},graphicsWidth{0},graphicsHeight{0};
std::atomic<unsigned> graphicsSwaps{0},graphicsImages{0},graphicsFrames{0},graphicsAreas{0},graphicsViews{0},graphicsScissors{0},graphicsQuality{0},graphicsFailures{0};
std::atomic<unsigned> graphicsEffectImages{0};
std::atomic<int> graphicsSourceWidth{0},graphicsSourceHeight{0};
std::atomic<int> graphicsSceneWidth{0},graphicsSceneHeight{0};
std::atomic<int> renderScaleStatus{0},renderOutputWidth{0},renderOutputHeight{0};
std::atomic<float> renderGameScale{-1.f},renderAppliedScale{-1.f};
std::atomic<unsigned> renderScaleCalls{0},renderReadbacks{0},renderReadbackErrors{0};
std::atomic<int> renderReadbackWidth{0},renderReadbackHeight{0};
std::atomic<int> nativeResolutionRequests{0},nativeResolutionStatus{0};
void(*realSetResolution)(int,int,bool,int)=nullptr;
bool engineOutputSize(P b,int& w,int& h){
    P screen=read<P>(b+offsets().screenSlot),table=read<P>(screen);
    if(read<P>(table+offsets().screenWidthGetter)!=b+profile::active->graphicsScreenWidth||read<P>(table+offsets().screenHeightGetter)!=b+profile::active->graphicsScreenHeight)return false;
    w=read<int>(screen+offsets().screenWidth);h=read<int>(screen+offsets().screenHeight);
    if(w<320||h<240||w>8192||h>8192)return false;
    renderOutputWidth=w;renderOutputHeight=h;return true;
}
GraphicsConfig graphicsConfiguration(){
    std::lock_guard<std::mutex> lock(graphicsMutex);
    if(!graphicsFrozen){if(graphicsConfigured)graphicsApplied=graphicsRequested;graphicsFrozen=true;}
    return graphicsApplied;
}
struct RenderSize { uint32_t width=0,height=0,newWidth=0,newHeight=0; bool changed()const{return width!=newWidth||height!=newHeight;} };
std::unordered_map<uint64_t,RenderSize> renderImages,renderViews,renderFrames,renderCommands,renderSwaps;
template<class T>uint64_t renderId(T h){return (uint64_t)h;}
template<class T>void rememberRender(std::unordered_map<uint64_t,RenderSize>& m,T h,RenderSize s){
    if(m.size()<32768||m.count(renderId(h)))m[renderId(h)]=s;
    else graphicsFailures++;
}
#include "effects.hpp"
#include "frame_rate.hpp"
#include "vegetation.hpp"
#include "resolution.hpp"
RenderSize chooseRenderSize(uint32_t w,uint32_t h,bool attachment,const GraphicsConfig& c){
    RenderSize s{w,h,w,h};
    if(!graphicsVerified||!c.active||graphicsError==-4)return s;
    if(attachment&&particleResolution::halfTarget(w,h,c))return s;
    // Diagnostic modes: 0=game extents, 1=Vulkan scene/output sizing,
    // 2=experimental PostProcessLayer sizing. Only submitted draws prove sizing.
    // Full output resizing is enabled only with the matching native ReadPixels
    // adapter. It resizes the CPU texture before reading the physical extent.
    if((c.path==1||c.path==3)&&c.resolution&&photoReady&&mainRenderSize(w,h,c)){s.newWidth=c.width;s.newHeight=c.height;return s;}
    if(!attachment||!c.effects)return s;
    return effectSize(s, c);
}

#include "vulkan_renderer.hpp"
void updateGraphics(P b){
    auto c=graphicsConfiguration();
    if(!graphicsVerified)return;
    updateFrameRate(b, c);
    updateResolution(b, c);
}
void installGraphics(P address){
    if(!photoReady){graphicsError=-9;return;}
    for(const auto& pin:profile::active->graphicsPins){unsigned char bytes[16]{};
        if(!readMemory(address+pin.rva,bytes,16)||std::memcmp(bytes,pin.bytes,16)!=0){graphicsError=-1;return;}}
    if(hookFunction((void*)(address+profile::active->graphicsQualityFloat),(void*)qualityFloatHook,(void**)&realQualityFloat)!=0){graphicsError=-2;return;}
    if(hookFunction((void*)(address+profile::active->graphicsVulkanInitialize),(void*)gameVulkanInitializeHook,(void**)&realVulkanInitialize)!=0){graphicsError=-3;return;}
    if(hookFunction((void*)(address+profile::active->graphicsSetResolution),(void*)screenResolutionHook,(void**)&realSetResolution)!=0){graphicsError=-10;return;}
    if(hookFunction((void*)(address+profile::active->graphicsRebuildScene),(void*)rebuildSceneHook,(void**)&realRebuildScene)!=0||
       hookFunction((void*)(address+profile::active->graphicsPostProcessUpdate),(void*)postProcessUpdateHook,(void**)&realPostProcessUpdate)!=0||
       hookFunction((void*)(address+profile::active->graphicsPrepareScene),(void*)prepareSceneHook,(void**)&realPrepareScene)!=0){graphicsError=-8;return;}
    particleResolution::install(address);
    graphicsVerified=true;
}
