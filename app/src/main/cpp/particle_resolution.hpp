#pragma once
#include "feature_pins.hpp"
#include "temporary_field.hpp"

namespace particleResolution {
std::atomic<bool> ready{false};
// Only an identity for the main layer whose native target was rebuilt.
// Vulkan may create the half-size attachments on another thread.
std::atomic<P> alignedLayer{0};
void(*originalPreCull)(void*,void*)=nullptr;

bool enabled(const GraphicsConfig& c){
    return c.path==3&&c.active&&c.resolution&&graphicsVerified&&ready&&graphicsError!=-4;
}
bool sharpening(){
    return read<uint8_t>(base.load()+profile::active->highQualityHalfParticle)==1;
}
bool screenLayer(P layer){
    return mainSceneLayer(layer)&&!read<P>(layer+offsets().layerFinalTarget,P(-1));
}
bool outputMatches(P layer,const GraphicsConfig& c){
    return read<int>(layer+offsets().layerOutputWidth)==c.width&&
        read<int>(layer+offsets().layerOutputHeight)==c.height;
}
bool targetMatches(P layer,const GraphicsConfig& c){
    const P target=read<P>(layer+offsets().layerTarget);
    if(!classIs(target,"RenderTexture"))return false;
    const P native=read<P>(target+offsets().nativeObject);
    return native&&read<int>(native+offsets().targetWidth)==c.width&&
        read<int>(native+offsets().targetHeight)==c.height;
}
// UpdateInnerTarget consumes the first pair. OnPreCull also uses the second
// pair for the post-process context. Both apply FSRScale to explicit sizes.
void withSceneSize(void* object,void* method,const GraphicsConfig& c,void(*original)(void*,void*)){
    const P layer=reinterpret_cast<P>(object);
    const auto& o=offsets();
    TemporaryField<int> w(layer+o.layerWidth,read<int>(layer+o.layerWidth),c.width);
    TemporaryField<int> h(layer+o.layerHeight,read<int>(layer+o.layerHeight),c.height);
    TemporaryField<int> secondW(layer+o.layerSecondWidth,read<int>(layer+o.layerSecondWidth),c.width);
    TemporaryField<int> secondH(layer+o.layerSecondHeight,read<int>(layer+o.layerSecondHeight),c.height);
    TemporaryField<float> gain(layer+o.layerGain,read<float>(layer+o.layerGain),1.f);
    original(object,method);
}
void rebuild(void* object,void* method,const GraphicsConfig& c){
    const P layer=reinterpret_cast<P>(object);
    if(!enabled(c))return realRebuildScene(object,method);
    const bool active=sharpening();
    if((!active&&!alignedLayer)||!screenLayer(layer))return realRebuildScene(object,method);
    if(!active){
        alignedLayer=0;
        return realRebuildScene(object,method);
    }
    if(!outputMatches(layer,c))return realRebuildScene(object,method);
    withSceneSize(object,method,c,realRebuildScene);
    const bool matched=targetMatches(layer,c);
    alignedLayer=matched?layer:0;
    renderScaleCalls++;
    renderScaleStatus=matched?1:-2;
    __android_log_print(ANDROID_LOG_INFO,"vovotool","Half particle scene %dx%d matched=%d",c.width,c.height,matched);
}
void update(P layer,const GraphicsConfig& c){
    if(!enabled(c))return;
    const bool active=sharpening();
    const P previous=alignedLayer.load();
    if((!active&&!previous)||!screenLayer(layer))return;
    // A scene change can replace the main layer before the old one gets
    // another Update. Never carry its Vulkan sizing rule into the new scene.
    if(previous&&previous!=layer){
        alignedLayer=0;
        if(!active)return;
    }
    // Update refreshes cached screen dimensions before UpdateInnerTarget.
    // Only request that refresh once the engine output itself is ready.
    if(renderOutputWidth!=c.width||renderOutputHeight!=c.height)return;
    // Changing the in-game switch doesn't always rebuild the camera target.
    // Request the game's own refresh on both edges, including restoration.
    if(active&&previous==layer&&outputMatches(layer,c)&&targetMatches(layer,c))return;
    static P lastLayer=0;
    static bool lastActive=false;
    static int64_t nextRetry=0;
    const int64_t now=nowMs();
    if(layer==lastLayer&&active==lastActive&&now<nextRetry)return;
    lastLayer=layer;
    lastActive=active;
    nextRetry=now+1000;
    write<uint8_t>(layer+offsets().layerRefresh,1);
}
void preCull(void* object,void* method){
    const P layer=reinterpret_cast<P>(object);
    if(layer&&alignedLayer==layer){
        auto c=graphicsConfiguration();
        if(enabled(c)&&screenLayer(layer)&&outputMatches(layer,c)&&targetMatches(layer,c))
            return withSceneSize(object,method,c,originalPreCull);
    }
    originalPreCull(object,method);
}
bool halfTarget(uint32_t w,uint32_t h,const GraphicsConfig& c){
    // Exactly half now falls into mainRenderSize's 45%-115% range. Preserve
    // the depth and color pair even when effect enhancement is requested.
    return c.path==3&&c.active&&c.resolution&&alignedLayer&&
        w==uint32_t(c.width/2)&&h==uint32_t(c.height/2);
}
void install(P address){
    const auto& p=*profile::active;
    ready=pinsMatch(address,p.particleResolutionPins)&&read<uint8_t>(address+p.highQualityHalfParticle,0xff)<=1&&
        hookFunction((void*)(address+p.graphicsPreCull),(void*)preCull,(void**)&originalPreCull)==0;
}
}
