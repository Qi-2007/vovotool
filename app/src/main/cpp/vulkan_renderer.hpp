#pragma once

PFN_vkGetInstanceProcAddr realInstanceProc=nullptr;
PFN_vkGetDeviceProcAddr realDeviceProc=nullptr;
PFN_vkCreateSwapchainKHR realCreateSwap[2]{};
PFN_vkGetSwapchainImagesKHR realSwapImages[2]{};
PFN_vkCreateImage realCreateImage[2]{};
PFN_vkCreateImageView realCreateView[2]{};
PFN_vkCreateFramebuffer realCreateFrame[2]{};
PFN_vkCmdBeginRenderPass realBeginPass[2]{};
PFN_vkCmdEndRenderPass realEndPass[2]{};
PFN_vkCmdSetViewport realViewport[2]{};
PFN_vkCmdSetScissor realScissor[2]{};
PFN_vkDestroyImage realDestroyImage[2]{};
PFN_vkDestroyImageView realDestroyView[2]{};
PFN_vkDestroyFramebuffer realDestroyFrame[2]{};
PFN_vkDestroySwapchainKHR realDestroySwap[2]{};
PFN_vkResetCommandBuffer realResetCommand[2]{};
PFN_vkCmdCopyImageToBuffer realCopyImageToBuffer[2]{};
PFN_vkVoidFunction deviceProcHook(VkDevice,const char*);
uintptr_t(*realVulkanInitialize)()=nullptr;

template<bool Device=false>
VkResult createSwapHook(VkDevice d,const VkSwapchainCreateInfoKHR* p,const VkAllocationCallbacks* a,VkSwapchainKHR* out){
    auto c=graphicsConfiguration();auto info=*p;RenderSize s=chooseRenderSize(p->imageExtent.width,p->imageExtent.height,false,c);
    if(mainRenderSize(p->imageExtent.width,p->imageExtent.height,c)){graphicsSourceWidth=p->imageExtent.width;graphicsSourceHeight=p->imageExtent.height;}
    info.imageExtent={s.newWidth,s.newHeight};
    VkResult r=realCreateSwap[Device](d,&info,a,out);
    if(r!=VK_SUCCESS&&s.changed()){
        graphicsFailures++;graphicsError=-4;s.newWidth=s.width;s.newHeight=s.height;
        r=realCreateSwap[Device](d,p,a,out);info=*p;
    }
    if(r==VK_SUCCESS){renderprobe::swap(*out,info);std::lock_guard<std::mutex> lock(graphicsMutex);rememberRender(renderSwaps,*out,s);graphicsWidth=s.newWidth;graphicsHeight=s.newHeight;if(s.changed())graphicsSwaps++;}
    return r;
}
template<bool Device=false>
VkResult swapImagesHook(VkDevice d,VkSwapchainKHR h,uint32_t* n,VkImage* out){
    VkResult r=realSwapImages[Device](d,h,n,out);
    if((r==VK_SUCCESS||r==VK_INCOMPLETE)&&out&&n)renderprobe::swapImageList(h,*n,out);
    if((r==VK_SUCCESS||r==VK_INCOMPLETE)&&out&&n){std::lock_guard<std::mutex> lock(graphicsMutex);auto it=renderSwaps.find(renderId(h));
        if(it!=renderSwaps.end())for(uint32_t i=0;i<*n;i++)rememberRender(renderImages,out[i],it->second);}
    return r;
}
template<bool Device=false>
VkResult createImageHook(VkDevice d,const VkImageCreateInfo* p,const VkAllocationCallbacks* a,VkImage* out){
    auto c=graphicsConfiguration();auto info=*p;
    bool attachment=(p->usage&(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT))!=0;
    RenderSize s{p->extent.width,p->extent.height,p->extent.width,p->extent.height};
    if((p->usage&VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)&&mainRenderSize(s.width,s.height,c)&&
       !particleResolution::halfTarget(s.width,s.height,c)){
        graphicsSceneWidth=s.width;graphicsSceneHeight=s.height;
    }
    if(attachment&&p->imageType==VK_IMAGE_TYPE_2D&&p->extent.depth==1&&p->arrayLayers==1)
        s=chooseRenderSize(s.width,s.height,true,c);
    info.extent.width=s.newWidth;info.extent.height=s.newHeight;
    VkResult r=realCreateImage[Device](d,&info,a,out);
    if(r==VK_SUCCESS){renderprobe::image(*out,info);std::lock_guard<std::mutex> lock(graphicsMutex);rememberRender(renderImages,*out,s);if(s.changed()){graphicsImages++;if(!mainRenderSize(s.width,s.height,c))graphicsEffectImages++;}
        static std::unordered_map<uint64_t,bool> observed;
        uint64_t key=(uint64_t(s.width)<<32)|s.height;
        if(c.active&&attachment&&observed.size()<64&&!observed.count(key)){observed[key]=true;__android_log_print(ANDROID_LOG_INFO,"vovotool","Render attachment %ux%u -> %ux%u format=%d usage=0x%x",s.width,s.height,s.newWidth,s.newHeight,int(p->format),unsigned(p->usage));}}
    else if(s.changed()){graphicsFailures++;graphicsError=-5;}
    return r;
}
template<bool Device=false>
VkResult createViewHook(VkDevice d,const VkImageViewCreateInfo* p,const VkAllocationCallbacks* a,VkImageView* out){
    VkResult r=realCreateView[Device](d,p,a,out);
    if(r==VK_SUCCESS)renderprobe::view(*out,*p);
    if(r==VK_SUCCESS&&p->subresourceRange.baseMipLevel==0){std::lock_guard<std::mutex> lock(graphicsMutex);auto it=renderImages.find(renderId(p->image));if(it!=renderImages.end())rememberRender(renderViews,*out,it->second);}
    return r;
}
template<bool Device=false>
VkResult createFrameHook(VkDevice d,const VkFramebufferCreateInfo* p,const VkAllocationCallbacks* a,VkFramebuffer* out){
    auto info=*p;RenderSize s{p->width,p->height,p->width,p->height};bool valid=p->attachmentCount>0&&p->attachmentCount<=32;
    {
        std::lock_guard<std::mutex> lock(graphicsMutex);
        for(uint32_t i=0;valid&&i<p->attachmentCount;i++){
            auto it=renderViews.find(renderId(p->pAttachments[i]));
            if(it==renderViews.end()){valid=false;break;}
            const auto& t=it->second;
            if(i==0){s.newWidth=t.newWidth;s.newHeight=t.newHeight;}
            if(t.width!=p->width||t.height!=p->height||t.newWidth!=s.newWidth||t.newHeight!=s.newHeight)valid=false;
        }
    }
    if(!valid){s.newWidth=s.width;s.newHeight=s.height;}
    info.width=s.newWidth;info.height=s.newHeight;
    VkResult r=realCreateFrame[Device](d,&info,a,out);
    if(r==VK_SUCCESS){renderprobe::frame(*out,info);std::lock_guard<std::mutex> lock(graphicsMutex);rememberRender(renderFrames,*out,s);if(s.changed())graphicsFrames++;}
    else if(s.changed()){graphicsFailures++;graphicsError=-6;}
    return r;
}
VkRect2D scaleRenderRect(VkRect2D r,RenderSize s){
    const float x=float(s.newWidth)/s.width,y=float(s.newHeight)/s.height;
    r.offset.x=std::clamp(int(std::lround(r.offset.x*x)),0,int(s.newWidth));r.offset.y=std::clamp(int(std::lround(r.offset.y*y)),0,int(s.newHeight));
    r.extent.width=std::min(uint32_t(std::lround(r.extent.width*x)),s.newWidth-std::min(uint32_t(r.offset.x),s.newWidth));
    r.extent.height=std::min(uint32_t(std::lround(r.extent.height*y)),s.newHeight-std::min(uint32_t(r.offset.y),s.newHeight));return r;
}
template<bool Device=false>
void beginPassHook(VkCommandBuffer cmd,const VkRenderPassBeginInfo* p,VkSubpassContents contents){
    auto info=*p;{
        std::lock_guard<std::mutex> lock(graphicsMutex);renderCommands.erase(renderId(cmd));auto it=renderFrames.find(renderId(p->framebuffer));
        if(it!=renderFrames.end()&&it->second.changed()){rememberRender(renderCommands,cmd,it->second);info.renderArea=scaleRenderRect(p->renderArea,it->second);graphicsAreas++;}
    }
    realBeginPass[Device](cmd,&info,contents);
    renderprobe::beginPass(cmd,info);
}
template<bool Device=false>
void endPassHook(VkCommandBuffer c){realEndPass[Device](c);renderprobe::endPass(c);std::lock_guard<std::mutex> lock(graphicsMutex);renderCommands.erase(renderId(c));}
RenderSize commandRenderSize(VkCommandBuffer cmd){std::lock_guard<std::mutex> lock(graphicsMutex);auto it=renderCommands.find(renderId(cmd));return it==renderCommands.end()?RenderSize{}:it->second;}
template<bool Device=false>
void viewportHook(VkCommandBuffer cmd,uint32_t first,uint32_t n,const VkViewport* p){
    auto s=commandRenderSize(cmd);if(!s.width||!n||n>16){realViewport[Device](cmd,first,n,p);renderprobe::viewport(cmd,first,n,p);return;}
    VkViewport copy[16];std::copy(p,p+n,copy);float x=float(s.newWidth)/s.width,y=float(s.newHeight)/s.height;
    for(uint32_t i=0;i<n;i++){copy[i].x*=x;copy[i].y*=y;copy[i].width*=x;copy[i].height*=y;}
    realViewport[Device](cmd,first,n,copy);renderprobe::viewport(cmd,first,n,copy);graphicsViews++;
}
template<bool Device=false>
void scissorHook(VkCommandBuffer cmd,uint32_t first,uint32_t n,const VkRect2D* p){
    auto s=commandRenderSize(cmd);if(!s.width||!n||n>16){realScissor[Device](cmd,first,n,p);renderprobe::scissor(cmd,first,n,p);return;}
    VkRect2D copy[16];for(uint32_t i=0;i<n;i++)copy[i]=scaleRenderRect(p[i],s);realScissor[Device](cmd,first,n,copy);renderprobe::scissor(cmd,first,n,copy);graphicsScissors++;
}
template<bool Device=false>
void destroyImageHook(VkDevice d,VkImage h,const VkAllocationCallbacks* a){realDestroyImage[Device](d,h,a);renderprobe::destroyImage(h);std::lock_guard<std::mutex> lock(graphicsMutex);renderImages.erase(renderId(h));}
template<bool Device=false>
void destroyViewHook(VkDevice d,VkImageView h,const VkAllocationCallbacks* a){realDestroyView[Device](d,h,a);renderprobe::destroyView(h);std::lock_guard<std::mutex> lock(graphicsMutex);renderViews.erase(renderId(h));}
template<bool Device=false>
void destroyFrameHook(VkDevice d,VkFramebuffer h,const VkAllocationCallbacks* a){realDestroyFrame[Device](d,h,a);renderprobe::destroyFrame(h);std::lock_guard<std::mutex> lock(graphicsMutex);renderFrames.erase(renderId(h));}
template<bool Device=false>
void destroySwapHook(VkDevice d,VkSwapchainKHR h,const VkAllocationCallbacks* a){realDestroySwap[Device](d,h,a);std::lock_guard<std::mutex> lock(graphicsMutex);renderSwaps.erase(renderId(h));}
template<bool Device=false>
VkResult resetCommandHook(VkCommandBuffer c,VkCommandBufferResetFlags f){VkResult r=realResetCommand[Device](c,f);if(r==VK_SUCCESS){std::lock_guard<std::mutex> lock(graphicsMutex);renderCommands.erase(renderId(c));}return r;}
template<bool Device=false>
void copyImageToBufferHook(VkCommandBuffer cmd,VkImage image,VkImageLayout layout,VkBuffer buffer,uint32_t count,const VkBufferImageCopy* regions){
    if(regions&&count<=32){
        std::lock_guard<std::mutex> lock(graphicsMutex);auto it=renderImages.find(renderId(image));
        for(uint32_t i=0;i<count;i++){
            const auto& r=regions[i];
            if(r.imageExtent.width>=1280&&r.imageExtent.height>=720){renderReadbackWidth=r.imageExtent.width;renderReadbackHeight=r.imageExtent.height;renderReadbacks++;}
            if(it!=renderImages.end()&&r.imageSubresource.mipLevel<32){
                uint32_t w=std::max(1u,it->second.newWidth>>r.imageSubresource.mipLevel),h=std::max(1u,it->second.newHeight>>r.imageSubresource.mipLevel);
                if(r.imageOffset.x<0||r.imageOffset.y<0||uint64_t(r.imageOffset.x)+r.imageExtent.width>w||uint64_t(r.imageOffset.y)+r.imageExtent.height>h)renderReadbackErrors++;
            }
        }
    }
    realCopyImageToBuffer[Device](cmd,image,layout,buffer,count,regions);
}
template<bool Device>
PFN_vkVoidFunction interceptRenderProc(const char* name,PFN_vkVoidFunction real){
    if(!name||!real||!graphicsVerified)return real;
    std::lock_guard<std::mutex> lock(graphicsMutex);
    if(std::strcmp(name,"vkGetDeviceProcAddr")==0){
        if(real==(PFN_vkVoidFunction)deviceProcHook)return real;
        if(realDeviceProc&&(PFN_vkVoidFunction)realDeviceProc!=real){graphicsError=-7;return real;}
        if(!realDeviceProc)realDeviceProc=(PFN_vkGetDeviceProcAddr)real;
        return (PFN_vkVoidFunction)deviceProcHook;
    }
    // An instance trampoline and the device entry can legitimately differ.
    // Never redirect an existing wrapper to a different implementation.
#define RENDER_PROC(N,F,S,B) if(std::strcmp(name,N)==0){ \
        if(real==(PFN_vkVoidFunction)F<false>||real==(PFN_vkVoidFunction)F<true>)return real; \
        if(S[Device]&&(PFN_vkVoidFunction)S[Device]!=real){graphicsError=-7;return real;} \
        if(!S[Device])S[Device]=reinterpret_cast<decltype(&F<Device>)>(real); \
        graphicsHooks.fetch_or(B);return (PFN_vkVoidFunction)F<Device>; \
    }
    RENDER_PROC("vkCreateSwapchainKHR",createSwapHook,realCreateSwap,1)
    RENDER_PROC("vkGetSwapchainImagesKHR",swapImagesHook,realSwapImages,2)
    RENDER_PROC("vkCreateImage",createImageHook,realCreateImage,4)
    RENDER_PROC("vkCreateImageView",createViewHook,realCreateView,8)
    RENDER_PROC("vkCreateFramebuffer",createFrameHook,realCreateFrame,16)
    RENDER_PROC("vkCmdBeginRenderPass",beginPassHook,realBeginPass,32)
    RENDER_PROC("vkCmdEndRenderPass",endPassHook,realEndPass,64)
    RENDER_PROC("vkCmdSetViewport",viewportHook,realViewport,128)
    RENDER_PROC("vkCmdSetScissor",scissorHook,realScissor,256)
    RENDER_PROC("vkDestroyImage",destroyImageHook,realDestroyImage,512)
    RENDER_PROC("vkDestroyImageView",destroyViewHook,realDestroyView,1024)
    RENDER_PROC("vkDestroyFramebuffer",destroyFrameHook,realDestroyFrame,2048)
    RENDER_PROC("vkDestroySwapchainKHR",destroySwapHook,realDestroySwap,4096)
    RENDER_PROC("vkResetCommandBuffer",resetCommandHook,realResetCommand,8192)
    RENDER_PROC("vkCmdCopyImageToBuffer",copyImageToBufferHook,realCopyImageToBuffer,16384)
#undef RENDER_PROC
    return renderprobe::wrap(name,real);
}
PFN_vkVoidFunction instanceProcHook(VkInstance h,const char* n){return interceptRenderProc<false>(n,realInstanceProc(h,n));}
PFN_vkVoidFunction deviceProcHook(VkDevice h,const char* n){return interceptRenderProc<true>(n,realDeviceProc(h,n));}
uintptr_t gameVulkanInitializeHook(){
    // The game resolves its Vulkan table here. Replace its writable resolver
    // slot, without detouring Android's short/branch-sharing loader functions.
    P slot=base.load()+offsets().vulkanSlot;
    auto real=read<PFN_vkGetInstanceProcAddr>(slot);
    if(real&&real!=instanceProcHook){realInstanceProc=real;write<PFN_vkGetInstanceProcAddr>(slot,instanceProcHook);}
    else if(!real)graphicsError=-3;
    return realVulkanInitialize();
}
