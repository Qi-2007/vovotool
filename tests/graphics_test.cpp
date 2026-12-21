// Exercise production geometry/resource tracking without loading the game.
#include <atomic>
#include <mutex>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <cassert>
#include <cstdio>
#include <android/log.h>
using P=uintptr_t;
std::atomic<P> base{0};
unsigned char fakeMemory[0xe000]{};bool emulate=false;
int64_t nowMs(){return 5000;}
template<class T>T read(P p,T fallback={}){if(!emulate||p<0x1000||p+sizeof(T)>sizeof(fakeMemory))return fallback;T value;std::memcpy(&value,fakeMemory+p,sizeof(value));return value;}
template<class T>void write(P p,T value){assert(emulate&&p>=0x1000&&p+sizeof(T)<=sizeof(fakeMemory));std::memcpy(fakeMemory+p,&value,sizeof(value));}
bool readMemory(P,void*,size_t){return false;}
bool classIs(P p,const char* n){return emulate&&(((p==0x1000||p==0x6000||p==0xa000)&&std::strcmp(n,"PostProcessLayer")==0)||((p==0x2000||p==0x7000||p==0xb000)&&std::strcmp(n,"Camera")==0)||((p==0x3000||p==0x8000||p==0xc000)&&std::strcmp(n,"RenderTexture")==0)||(p==0x5000&&std::strcmp(n,"Texture2D")==0));}
void* fakeMainCamera(void*){return (void*)0x2000;}
int (*hookFunction)(void*,void*,void**)=nullptr;
#include "profile.hpp"
void updateUidVisibility(P){}
#include "graphics.hpp"
#include "photo.hpp"
PhotoRect seenPhoto{};const PhotoRect* seenPhotoPointer=nullptr;
int resizeCalls=0,readCalls=0;bool allowResize=true;
int fakeTextureWidth(void*){return read<int>(0x51e0);}
int fakeTextureHeight(void*){return read<int>(0x51e4);}
bool fakePhotoResize(void*,int w,int h){resizeCalls++;if(!allowResize)return false;write<int>(0x51e0,w);write<int>(0x51e4,h);return true;}
void fakePhotoRead(void*,const PhotoRect* r,int,int,bool){readCalls++;seenPhoto=*r;seenPhotoPointer=r;}
int seenResolutionW=0,seenResolutionH=0,seenRefresh=0;bool seenFullscreen=false;
void fakeSetResolution(int w,int h,bool fullscreen,int refresh){seenResolutionW=w;seenResolutionH=h;seenFullscreen=fullscreen;seenRefresh=refresh;}
VkFramebufferCreateInfo seenFrame{};
VkResult fakeFrame(VkDevice,const VkFramebufferCreateInfo* p,const VkAllocationCallbacks*,VkFramebuffer* out){seenFrame=*p;*out=(VkFramebuffer)300;return VK_SUCCESS;}
void fakeBegin(VkCommandBuffer,const VkRenderPassBeginInfo*,VkSubpassContents){}
void fakeEnd(VkCommandBuffer){}
VkResult fakeReset(VkCommandBuffer,VkCommandBufferResetFlags){return VK_SUCCESS;}
void fakeCopy(VkCommandBuffer,VkImage,VkImageLayout,VkBuffer,uint32_t,const VkBufferImageCopy*){}
VkExtent2D seenSwap{};
VkResult fakeSwap(VkDevice,const VkSwapchainCreateInfoKHR* p,const VkAllocationCallbacks*,VkSwapchainKHR* out){seenSwap=p->imageExtent;*out=(VkSwapchainKHR)900;return VK_SUCCESS;}
int preparedW=0,preparedH=0;
void fakePrepare(void* layer,void*){preparedW=read<int>((P)layer+0x94);preparedH=read<int>((P)layer+0x98);}
void fakeRebuild(void* object,void*){
    const P layer=(P)object,native=read<P>(read<P>(layer+0xb8)+0x10);
    float gain=read<uint8_t>(layer+0x160)?read<float>(layer+0x168):1.f;
    write<int>(native+0xe0,int(std::floor(read<int>(layer+0x94)*gain))&~1);
    write<int>(native+0xe4,int(std::floor(read<int>(layer+0x98)*gain))&~1);
}
static int seenSecondW,seenSecondH;
static float seenGain;
static int refreshCount;
static void fakePreCull(void* layer,void* method){
    fakePrepare(layer,method);
    seenSecondW=read<int>((P)layer+0x9c);
    seenSecondH=read<int>((P)layer+0xa0);
    seenGain=read<float>((P)layer+0x168);
}
static void fakeUpdate(void* layer,void* method){
    if(!read<uint8_t>((P)layer+0x85))return;
    write<uint8_t>((P)layer+0x85,0);
    refreshCount++;
    write<int>((P)layer+0xb0,renderOutputWidth.load());write<int>((P)layer+0xb4,renderOutputHeight.load());
    rebuildSceneHook(layer,method);
}

static void checkParticleResolution(const profile::Profile& config){
    auto mock=config;
    mock.graphicsMainCamera=(P)&fakeMainCamera;
    mock.highQualityHalfParticle=0x5500;
    profile::active=&mock;
    auto& c=graphicsApplied;
    c={};
    c.active=c.resolution=true;
    c.path=3;
    c.nativeWidth=2400;c.nativeHeight=1080;
    renderOutputWidth=c.width=2040;renderOutputHeight=c.height=916;
    realRebuildScene=fakeRebuild;
    realPostProcessUpdate=fakeUpdate;
    particleResolution::originalPreCull=fakePreCull;
    particleResolution::ready=true;
    particleResolution::layers.clear();
    particleResolution::publish();
    particleResolution::originalDisable=+[](void*,void*){};
    refreshCount=0;
    void* layer=(void*)0x1000;
    write<uint8_t>(0x10d1,0);
    write<int>(0x10b0,c.width);write<int>(0x10b4,c.height);
    write<int>(0x1094,1280);write<int>(0x1098,574);
    write<int>(0x109c,1280);write<int>(0x10a0,574);
    write<uint8_t>(0x1160,0);write<float>(0x1168,.8f);
    write<uint8_t>(0x5500,0);
    rebuildSceneHook(layer,nullptr);
    postProcessUpdateHook(layer,nullptr);
    assert(!refreshCount&&read<int>(0x40e0)==1280&&read<int>(0x40e4)==574);
    assert(chooseRenderSize(1280,574,true,c).newWidth==2040);

    write<uint8_t>(0x5500,1);
    for(P offset:{0x18,0xd1}){
        write<uint8_t>(0x1000+offset,1);
        postProcessUpdateHook(layer,nullptr);
        write<uint8_t>(0x1000+offset,0);
    }
    write<P>(0x10a8,0x3000);
    postProcessUpdateHook(layer,nullptr);
    write<P>(0x10a8,0);
    renderOutputWidth=2400;
    write<int>(0x10b0,2400);
    postProcessUpdateHook(layer,nullptr);
    renderOutputWidth=c.width; // layer still has the old width until Update
    rebuildSceneHook(layer,nullptr);
    assert(read<int>(0x40e0)==1280);
    c.resolution=false;postProcessUpdateHook(layer,nullptr);c.resolution=true;
    c.active=false;postProcessUpdateHook(layer,nullptr);c.active=true;
    particleResolution::ready=false;postProcessUpdateHook(layer,nullptr);particleResolution::ready=true;
    assert(!refreshCount&&!particleResolution::keepHalfSize);

    postProcessUpdateHook(layer,nullptr);
    assert(refreshCount==1&&read<int>(0x40e0)==2040&&read<int>(0x40e4)==916);
    assert(renderScaleStatus==1&&particleResolution::layers.at(0x1000).aligned);
    postProcessUpdateHook(layer,nullptr);
    assert(refreshCount==1);
    for(bool effects:{false,true}){
        c.effects=effects;
        assert(!chooseRenderSize(1020,458,true,c).changed());
        assert(chooseRenderSize(1280,574,true,c).newWidth==2040);
        assert(!chooseRenderSize(2040,916,false,c).changed());
    }
    c.effects=false;
    write<uint8_t>(0x1160,1);
    rebuildSceneHook(layer,nullptr);
    assert(read<int>(0x40e0)==2040&&read<int>(0x40e4)==916);
    particleResolution::preCull(layer,nullptr);
    assert(preparedW==2040&&preparedH==916&&seenSecondW==2040&&seenSecondH==916&&seenGain==1.f);
    assert(read<int>(0x1094)==1280&&read<int>(0x1098)==574&&read<int>(0x109c)==1280&&read<int>(0x10a0)==574);
    assert(read<float>(0x1168)==.8f&&read<uint8_t>(0x1160)==1&&read<uint8_t>(0x5500)==1);
    // A changed or offscreen target must never get dimensions from the previous frame.
    write<int>(0x40e0,1280);
    particleResolution::preCull(layer,nullptr);
    assert(preparedW==1280&&seenSecondW==1280);
    write<int>(0x40e0,2040);
    write<uint8_t>(0x10d1,1);
    particleResolution::preCull(layer,nullptr);
    assert(preparedW==1280);
    write<uint8_t>(0x10d1,0);

    write<uint8_t>(0x1160,0);
    write<uint8_t>(0x5500,0);
    postProcessUpdateHook(layer,nullptr);
    postProcessUpdateHook(layer,nullptr);
    particleResolution::preCull(layer,nullptr);
    assert(refreshCount==2&&!particleResolution::keepHalfSize&&preparedW==1280&&preparedH==574);
    assert(read<int>(0x40e0)==1280&&read<int>(0x40e4)==574);
    assert(chooseRenderSize(1020,458,true,c).newWidth==2040);

    // The two camera views render at full width and are composited later.
    renderOutputWidth=c.width=1920;renderOutputHeight=c.height=864;
    for(P L:{0x1000,0x6000,0xa000}){
        write<P>(L+0x260,L+0x1000);
        write<P>(L+0x1010,L+0x1100);
        write<P>(L+0xb8,L+0x2000);
        write<P>(L+0x2010,L+0x3000);
        write<int>(L+0xb0,c.width);write<int>(L+0xb4,c.height);
        write<int>(L+0x94,1280);write<int>(L+0x98,576);
        write<int>(L+0x9c,1280);write<int>(L+0xa0,576);
        fakeRebuild((void*)L,nullptr);
    }
    write<uint8_t>(0x5500,1);
    write<uint8_t>(0x60d1,1);
    write<int>(0x7100+offsets().cameraDualMode,2);
    void* right=(void*)0x6000;
    void* extra=(void*)0xa000;
    postProcessUpdateHook(right,nullptr);
    postProcessUpdateHook(layer,nullptr);
    postProcessUpdateHook(extra,nullptr);
    assert(particleResolution::layers.size()==3&&refreshCount==5);
    for(auto view:{layer,right,extra,right,layer}){
        postProcessUpdateHook(view,nullptr);
        particleResolution::preCull(view,nullptr);
        assert(preparedW==1920&&preparedH==864&&seenSecondW==1920&&seenSecondH==864);
        assert(read<int>((P)view+0x30e0)==1920&&read<int>((P)view+0x30e4)==864);
        assert(read<int>((P)view+0x94)==1280&&read<int>((P)view+0xa0)==576);
    }
    assert(refreshCount==5&&!chooseRenderSize(960,432,true,c).changed());
    particleResolution::disable(extra,nullptr);
    assert(particleResolution::layers.size()==2&&particleResolution::keepHalfSize);
    struct SizePair {int w,h;};
    for(auto size:{SizePair{512,512},SizePair{960,432},SizePair{480,216},SizePair{960,864}}){
        write<int>(0xd0e0,size.w);write<int>(0xd0e4,size.h);
        postProcessUpdateHook(extra,nullptr);
        particleResolution::preCull(extra,nullptr);
        assert(preparedW==1280&&refreshCount==5);
    }
    write<P>(0x60a8,0xc000); // redirected to a small offscreen texture
    particleResolution::preCull(right,nullptr);
    assert(preparedW==1280);
    write<P>(0x60a8,0);
    write<uint8_t>(0x5500,0);
    postProcessUpdateHook(right,nullptr);
    assert(read<int>(0x90e0)==1280&&read<int>(0x40e0)==1920&&particleResolution::keepHalfSize);
    postProcessUpdateHook(layer,nullptr);
    assert(read<int>(0x40e0)==1280&&refreshCount==7&&!particleResolution::keepHalfSize);
    write<uint8_t>(0x5500,1);
    rebuildSceneHook(right,nullptr);
    particleResolution::disable(right,nullptr);
    assert(!particleResolution::keepHalfSize&&particleResolution::layers.empty());
    particleResolution::preCull(right,nullptr);
    assert(preparedW==1280&&chooseRenderSize(960,432,true,c).changed());
    profile::active=&config;
}
int main(){
    auto mock=profile::cn;
    mock.graphicsMainCamera=(P)&fakeMainCamera;
    profile::active=&mock;
    graphicsVerified=true;photoReady=true;
    auto deviceReset=+[](VkCommandBuffer,VkCommandBufferResetFlags){return VK_NOT_READY;};
    auto instance=(PFN_vkResetCommandBuffer)interceptRenderProc<false>("vkResetCommandBuffer",(PFN_vkVoidFunction)fakeReset);
    auto device=(PFN_vkResetCommandBuffer)interceptRenderProc<true>("vkResetCommandBuffer",(PFN_vkVoidFunction)deviceReset);
    assert(instance(nullptr,0)==VK_SUCCESS&&device(nullptr,0)==VK_NOT_READY&&graphicsError==0);
    assert(interceptRenderProc<true>("vkResetCommandBuffer",(PFN_vkVoidFunction)fakeReset)==(PFN_vkVoidFunction)fakeReset);
    assert(graphicsError==-7&&device(nullptr,0)==VK_NOT_READY);
    graphicsError=0;
    GraphicsConfig c;c.active=true;c.resolution=true;c.nativeWidth=3200;c.nativeHeight=2000;c.width=2240;c.height=1400;c.path=2;
    auto s=chooseRenderSize(3200,2000,true,c);assert(!s.changed());
    assert(!chooseRenderSize(2429,1518,false,c).changed()); // output/photo dimensions remain native
    assert(!chooseRenderSize(1476,922,true,c).changed()); // scene changes happen above Vulkan
    assert(!chooseRenderSize(1024,1024,true,c).changed());
    assert(!chooseRenderSize(64,40,true,c).changed());
    c.path=1;assert(chooseRenderSize(1476,922,true,c).newWidth==2240);
    assert(chooseRenderSize(2429,1518,false,c).newWidth==2240);
    graphicsSourceWidth=2429;graphicsSourceHeight=1518;
    assert(chooseRenderSize(2429,1518,true,c).newWidth==2240); // output and photo must now agree on the custom size
    assert(chooseRenderSize(1476,922,true,c).newWidth==2240); // scene still uses the old Vulkan path
    c.width=3200;c.height=2000;assert(chooseRenderSize(2429,1518,true,c).newWidth==3200);
    assert(chooseRenderSize(1476,922,true,c).newWidth==3200);c.width=2240;c.height=1400;
    photoReady=false;assert(!chooseRenderSize(2429,1518,false,c).changed());photoReady=true;
    c.path=3;c.width=1920;c.height=1200;renderOutputWidth=1920;renderOutputHeight=1200;
    assert(chooseRenderSize(1166,728,true,c).newWidth==1920); // native output change lowers the game's default scene dimensions
    assert(!chooseRenderSize(583,364,true,c).changed()); // half-resolution effects stay independent
    assert(!chooseRenderSize(1920,1200,false,c).changed()); // physical and logical output already agree
    c.width=2240;c.height=1400;
    c.path=0;assert(!chooseRenderSize(1476,922,true,c).changed());c.path=2;
    c.active=false;assert(!chooseRenderSize(3200,2000,true,c).changed());c.active=true;
    graphicsError=-4;assert(!chooseRenderSize(3200,2000,true,c).changed());graphicsError=0;
    s={3200,2000,2240,1400};auto rect=scaleRenderRect({{0,0},{3200,2000}},s);assert(rect.extent.width==2240&&rect.extent.height==1400);
    rect=scaleRenderRect({{3100,1950},{200,200}},s);assert(rect.extent.width==70&&rect.extent.height==35);
    rect=scaleRenderRect({{4000,2500},{10,10}},s);assert(rect.extent.width==0&&rect.extent.height==0&&rect.offset.x==2240);
    c.resolution=false;c.effects=true;graphicsSourceWidth=2429;graphicsSourceHeight=1518;
    s=chooseRenderSize(1214,759,true,c);assert(s.newWidth==2428&&s.newHeight==1518);
    s=chooseRenderSize(607,380,true,c);assert(s.newWidth==3200&&s.newHeight==2000);
    assert(!chooseRenderSize(1214,759,false,c).changed());
    assert(!chooseRenderSize(512,512,true,c).changed());
    c.effects=false;assert(!chooseRenderSize(1214,759,true,c).changed());
    assert(vegetationValue("terrainDistance",400,50)==200);
    assert(vegetationValue("terrainDistance",60,10)==50);
    assert(vegetationValue("unrelatedSetting",500,10)==500);
    assert(vegetationValue("shadowDistance",500,100)==500);
    graphicsConfigured=true;graphicsRequested=c;graphicsRequested.fps=90;assert(graphicsConfiguration().fps==90);
    graphicsRequested.fps=30;assert(graphicsConfiguration().fps==90); // pending until next process
    graphicsConfigured=false;graphicsFrozen=false;graphicsApplied={};assert(!graphicsConfiguration().active);
    graphicsConfigured=true;graphicsRequested.active=true;assert(!graphicsConfiguration().active); // failed startup read stays transparent
    realCreateFrame[0]=fakeFrame;realBeginPass[0]=fakeBegin;realEndPass[0]=fakeEnd;realResetCommand[0]=fakeReset;
    renderViews[100]={3200,2000,2240,1400};renderViews[101]=renderViews[100];
    VkImageView views[]={(VkImageView)100,(VkImageView)101};VkFramebufferCreateInfo info{};
    info.attachmentCount=2;info.pAttachments=views;info.width=3200;info.height=2000;info.layers=1;VkFramebuffer frame{};
    assert(createFrameHook(nullptr,&info,nullptr,&frame)==VK_SUCCESS&&seenFrame.width==2240);
    VkRenderPassBeginInfo pass{};pass.framebuffer=frame;pass.renderArea.extent={3200,2000};auto cmd=(VkCommandBuffer)400;
    beginPassHook(cmd,&pass,VK_SUBPASS_CONTENTS_INLINE);assert(commandRenderSize(cmd).newWidth==2240);
    endPassHook(cmd);assert(commandRenderSize(cmd).width==0);
    beginPassHook(cmd,&pass,VK_SUBPASS_CONTENTS_INLINE);resetCommandHook(cmd,0);assert(commandRenderSize(cmd).width==0);
    views[1]=(VkImageView)999;createFrameHook(nullptr,&info,nullptr,&frame);assert(seenFrame.width==3200);
    graphicsApplied=c;graphicsApplied.active=true;graphicsApplied.resolution=true;graphicsApplied.effects=false;
    realCreateSwap[0]=fakeSwap;VkSwapchainCreateInfoKHR swap{};swap.imageExtent={2429,1518};VkSwapchainKHR chain{};
    createSwapHook(nullptr,&swap,nullptr,&chain);assert(seenSwap.width==2429&&seenSwap.height==1518);
    realCopyImageToBuffer[0]=fakeCopy;renderImages[700]={2429,1518,2429,1518};VkBufferImageCopy region{};region.imageExtent={2429,1518,1};
    copyImageToBufferHook(nullptr,(VkImage)700,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,{},1,&region);assert(renderReadbackErrors==0&&renderReadbacks==1);
    renderImages[700]={2429,1518,1920,1200};copyImageToBufferHook(nullptr,(VkImage)700,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,{},1,&region);assert(renderReadbackErrors==1); // detect the old photo regression
    for(float gain:{.5f,.6075f,.67f,.8f,1.f})for(int target:{1280,1920,2560,3200}){
        int input=sceneInputSize(target,gain),result=int(std::floor(float(input)*gain))&~1;assert(result==target);
    }
    emulate=true;write<P>(0x1260,0x2000);write<P>(0x10b8,0x3000);write<P>(0x3010,0x4000);
    write<int>(0x10b0,2429);write<int>(0x10b4,1518);write<float>(0x1088,1.f);write<float>(0x108c,1.f);
    write<uint8_t>(0x1160,1);write<float>(0x1168,.8f);
    graphicsApplied.path=2;graphicsApplied.width=1920;graphicsApplied.height=1200;realRebuildScene=fakeRebuild;realPrepareScene=fakePrepare;
    rebuildSceneHook((void*)0x1000,nullptr);assert(read<int>(0x40e0)==1920&&read<int>(0x40e4)==1200);
    assert(read<int>(0x1094)==0&&read<int>(0x1098)==0);
    prepareSceneHook((void*)0x1000,nullptr);assert(preparedW==1920&&preparedH==1200);
    assert(read<int>(0x1094)==0&&read<int>(0x1098)==0&&read<float>(0x1088)==1.f&&read<float>(0x108c)==1.f);
    write<uint8_t>(0x10d1,1);prepareSceneHook((void*)0x1000,nullptr);assert(preparedW==0&&preparedH==0); // extra cameras stay native
    realSetResolution=fakeSetResolution;graphicsApplied.path=3;graphicsApplied.width=1920;graphicsApplied.height=1200;
    screenResolutionHook(2429,1518,false,90);assert(seenResolutionW==1920&&seenResolutionH==1200&&!seenFullscreen&&seenRefresh==90);
    graphicsApplied.active=false;screenResolutionHook(2429,1518,true,60);assert(seenResolutionW==2429&&seenResolutionH==1518&&seenFullscreen&&seenRefresh==60);graphicsApplied.active=true;
    graphicsApplied.path=1;graphicsApplied.width=2240;graphicsApplied.height=1400;graphicsApplied.active=true;graphicsApplied.resolution=true;
    renderOutputWidth=2429;renderOutputHeight=1518;graphicsWidth=2240;graphicsHeight=1400;
    write<P>(0x5010,0x5100);write<P>(0x5100,0x5300);write<int(*)(void*)>(0x5450,fakeTextureWidth);write<int(*)(void*)>(0x5458,fakeTextureHeight);
    write<int>(0x51e0,2429);write<int>(0x51e4,1518);photoResize=fakePhotoResize;realPhotoRead=fakePhotoRead;
    PhotoRect full{0,0,2429,1518};photoReadHook((void*)0x5000,&full,0,0,false);
    assert(resizeCalls==1&&readCalls==1&&seenPhoto.width==2240&&seenPhoto.height==1400&&read<int>(0x51e0)==2240);
    assert(full.width==2429&&full.height==1518); // const caller Rect unchanged
    photoReadHook((void*)0x5000,&full,0,0,false);assert(resizeCalls==1&&readCalls==2); // reused texture
    graphicsApplied.width=3200;graphicsApplied.height=2000;graphicsWidth=3200;graphicsHeight=2000;
    write<int>(0x51e0,2429);write<int>(0x51e4,1518);photoReadHook((void*)0x5000,&full,0,0,false);
    assert(resizeCalls==2&&readCalls==3&&seenPhoto.width==3200&&seenPhoto.height==2000&&read<int>(0x51e0)==3200);
    PhotoRect partial{100,100,640,480};photoReadHook((void*)0x5000,&partial,0,0,false);assert(resizeCalls==2&&seenPhotoPointer==&partial);
    graphicsApplied.active=false;photoReadHook((void*)0x5000,&full,0,0,false);assert(resizeCalls==2&&seenPhotoPointer==&full);graphicsApplied.active=true;
    write<int>(0x51e0,2429);write<int>(0x51e4,1518);allowResize=false;int before=readCalls;
    photoReadHook((void*)0x5000,&full,0,0,false);assert(photoStatus==-3&&readCalls==before); // no read into failed allocation
    checkParticleResolution(profile::cn);
    checkParticleResolution(profile::global);
    puts("PASS: half-particle sharpening, hot toggle, camera and post-process sizes, Vulkan sizing and cleanup, engine experiments, photo resize before read for smaller/larger output, reused texture, partial/disabled pass-through, allocation failure");
}
