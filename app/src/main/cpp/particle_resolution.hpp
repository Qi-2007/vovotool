#pragma once
#include "feature_pins.hpp"
#include "temporary_field.hpp"

namespace particleResolution {
std::atomic<bool> ready{false};
void(*originalPreCull)(void*,void*)=nullptr;
void(*originalDisable)(void*,void*)=nullptr;

// Unity invokes layer callbacks on its game thread. Only publish the
// half-size rule to Vulkan, never a Unity object or the layer table.
struct LayerState {
    P camera=0;
    bool aligned=false;
    bool requested=false;
    int64_t retryAt=0;
};
thread_local std::unordered_map<P,LayerState> layers;
std::atomic<bool> keepHalfSize{false};

void publish(){
    keepHalfSize=std::any_of(layers.begin(),layers.end(),[](const auto& entry){return entry.second.aligned;});
}
void forget(P layer){
    if(layers.erase(layer))publish();
}
void disable(void* object,void* method){
    forget(reinterpret_cast<P>(object));
    originalDisable(object,method);
}

bool enabled(const GraphicsConfig& c){
    return c.path==3&&c.active&&c.resolution&&graphicsVerified&&ready&&graphicsError!=-4;
}
bool sharpening(){
    return read<uint8_t>(base.load()+profile::active->highQualityHalfParticle)==1;
}
struct Size { int w=0,h=0; };
Size textureSize(P target){
    if(!classIs(target,"RenderTexture"))return {};
    const P native=read<P>(target+offsets().nativeObject);
    if(!native)return {};
    return {read<int>(native+offsets().targetWidth),read<int>(native+offsets().targetHeight)};
}
bool outputMatches(P layer,const GraphicsConfig& c){
    return read<int>(layer+offsets().layerOutputWidth)==c.width&&
        read<int>(layer+offsets().layerOutputHeight)==c.height;
}
bool targetMatches(P layer,const GraphicsConfig& c){
    const auto size=textureSize(read<P>(layer+offsets().layerTarget));
    return size.w==c.width&&size.h==c.height;
}
bool sceneExtent(Size size,const GraphicsConfig& c){
    // Only additional views that Vulkan treats as a full scene. Exclude
    // half/quarter-size effects, shadow maps and partial-aspect views.
    return size.w>c.width/2&&size.h>c.height/2&&mainRenderSize(size.w,size.h,c);
}
P sceneCamera(P layer,const GraphicsConfig& c){
    const auto& o=offsets();
    if(!classIs(layer,"PostProcessLayer"))return 0;
    const P camera=read<P>(layer+o.layerCamera);
    if(!classIs(camera,"Camera"))return 0;
    const P finalTarget=read<P>(layer+o.layerFinalTarget,P(-1));
    const P main=reinterpret_cast<P>(reinterpret_cast<void*(*)(void*)>(base.load()+profile::active->graphicsMainCamera)(nullptr));
    const bool dummy=read<uint8_t>(layer+o.layerDisabled,1);
    if(camera==main&&!dummy&&!finalTarget&&!read<uint8_t>(layer+o.layerOffscreen,1))return camera;

    const P native=read<P>(camera+o.nativeObject);
    if(!native)return 0;
    const int mode=read<int>(native+o.cameraDualMode,-1);
    const bool split=mode==1||mode==2; // DualCameraMode.Left / Right
    if(!split&&(mode!=0||dummy||camera==main))return 0;
    if(finalTarget&&!sceneExtent(textureSize(finalTarget),c))return 0;
    // Some games render each view to a separate texture and composite them
    // later, without setting a dual-camera mode. Check the actual scene size.
    const auto inner=textureSize(read<P>(layer+o.layerTarget));
    if(inner.w||inner.h)return sceneExtent(inner,c)?camera:0;
    const Size requested{read<int>(layer+o.layerWidth),read<int>(layer+o.layerHeight)};
    return (split||sceneExtent(requested,c))?camera:0;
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
    const P camera=enabled(c)&&sharpening()?sceneCamera(layer,c):0;
    if(!camera||!outputMatches(layer,c)){
        forget(layer);
        return realRebuildScene(object,method);
    }
    withSceneSize(object,method,c,realRebuildScene);
    const bool matched=targetMatches(layer,c);
    auto& state=layers[layer];
    state={camera,matched,true,matched?0:nowMs()+1000};
    publish();
    renderScaleCalls++;
    renderScaleStatus=matched?1:-2;
    __android_log_print(ANDROID_LOG_INFO,"vovotool","Half particle scene %dx%d matched=%d layers=%zu",c.width,c.height,matched,layers.size());
}
void update(P layer,const GraphicsConfig& c){
    if(!enabled(c))return;
    const bool active=sharpening();
    auto it=layers.find(layer);
    if(!active&&it==layers.end())return;
    const P camera=sceneCamera(layer,c);
    if(it!=layers.end()&&it->second.camera!=camera){
        forget(layer);
        it=layers.end();
    }
    if(!camera||(!active&&it==layers.end()))return;
    // Update refreshes the cached output before calling UpdateInnerTarget.
    if(renderOutputWidth!=c.width||renderOutputHeight!=c.height)return;
    auto& state=layers[layer];
    if(active&&state.aligned&&outputMatches(layer,c)&&targetMatches(layer,c))return;
    if(!active&&!state.aligned){forget(layer);return;}
    // Each camera can rebuild or restore independently, in any order.
    const int64_t now=nowMs();
    if(state.requested==active&&now<state.retryAt)return;
    state.camera=camera;
    state.requested=active;
    state.retryAt=now+1000;
    write<uint8_t>(layer+offsets().layerRefresh,1);
}
void preCull(void* object,void* method){
    const P layer=reinterpret_cast<P>(object);
    auto it=layers.find(layer);
    if(it!=layers.end()&&it->second.aligned){
        auto c=graphicsConfiguration();
        if(enabled(c)&&outputMatches(layer,c)&&targetMatches(layer,c)&&sceneCamera(layer,c)==it->second.camera)
            return withSceneSize(object,method,c,originalPreCull);
    }
    originalPreCull(object,method);
}
bool halfTarget(uint32_t w,uint32_t h,const GraphicsConfig& c){
    return c.path==3&&c.active&&c.resolution&&keepHalfSize&&
        w==uint32_t(c.width/2)&&h==uint32_t(c.height/2);
}
void install(P address){
    const auto& p=*profile::active;
    ready=pinsMatch(address,p.particleResolutionPins)&&read<uint8_t>(address+p.highQualityHalfParticle,0xff)<=1&&
        hookFunction((void*)(address+p.graphicsLayerDisable),(void*)disable,(void**)&originalDisable)==0&&
        hookFunction((void*)(address+p.graphicsPreCull),(void*)preCull,(void**)&originalPreCull)==0;
}
}
