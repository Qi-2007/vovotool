#pragma once

bool mainRenderSize(uint32_t w,uint32_t h,const GraphicsConfig& c){
    if(c.nativeWidth<=0||c.nativeHeight<=0||w<320||h<240)return false;
    int referenceW=c.nativeWidth,referenceH=c.nativeHeight;
    if(c.path==3&&renderOutputWidth>0&&renderOutputHeight>0){referenceW=renderOutputWidth;referenceH=renderOutputHeight;}
    float sx=float(w)/referenceW,sy=float(h)/referenceH;
    return sx>=.45f&&sx<=1.15f&&sy>=.45f&&sy<=1.15f&&std::abs(sx/sy-1)<.08f;
}
void(*realRebuildScene)(void*,void*)=nullptr;
void(*realPostProcessUpdate)(void*,void*)=nullptr;
void(*realPrepareScene)(void*,void*)=nullptr;
bool mainSceneLayer(P layer){
    if(!classIs(layer,"PostProcessLayer")||read<uint8_t>(layer+offsets().layerDisabled)||read<uint8_t>(layer+offsets().layerOffscreen))return false;
    P camera=read<P>(layer+offsets().layerCamera);
    return classIs(camera,"Camera")&&camera==reinterpret_cast<P>(reinterpret_cast<void*(*)(void*)>(base.load()+profile::active->graphicsMainCamera)(nullptr));
}
#include "particle_resolution.hpp"
int sceneInputSize(int target,float gain){
    int input=static_cast<int>(std::ceil(double(target)/gain));
    for(int i=0;i<3&&((static_cast<int>(std::floor(float(input)*gain)))&~1)<target;i++)input++;
    return input;
}
void recordSceneTarget(P layer){
    P target=read<P>(layer+offsets().layerTarget),native=read<P>(target+offsets().nativeObject);
    if(!classIs(target,"RenderTexture")||!native)return;
    int w=read<int>(native+offsets().targetWidth),h=read<int>(native+offsets().targetHeight);
    if(w>0&&h>0&&w<=8192&&h<=8192){graphicsSceneWidth=w;graphicsSceneHeight=h;}
}
void rebuildSceneHook(void* object,void* method){
    P layer=reinterpret_cast<P>(object);auto c=graphicsConfiguration();
    if(c.path==3)return particleResolution::rebuild(object,method,c);
    if(c.path!=2){realRebuildScene(object,method);return;}
    bool main=mainSceneLayer(layer);
    int oldW=0,oldH=0;bool adjusted=false;
    float gain=read<uint8_t>(layer+offsets().layerUpscale)?read<float>(layer+offsets().layerGain):1.f;
    if(main){
        float nativeScale=read<float>(layer+offsets().layerScale);renderGameScale=nativeScale*gain;
        if(c.active&&c.resolution&&std::isfinite(gain)&&gain>=.1f&&gain<=4){
            oldW=read<int>(layer+offsets().layerWidth);oldH=read<int>(layer+offsets().layerHeight);
            write<int>(layer+offsets().layerWidth,sceneInputSize(c.width,gain));write<int>(layer+offsets().layerHeight,sceneInputSize(c.height,gain));adjusted=true;
        }
    }
    realRebuildScene(object,method);
    if(adjusted){write<int>(layer+offsets().layerWidth,oldW);write<int>(layer+offsets().layerHeight,oldH);renderScaleCalls++;}
    if(main){
        recordSceneTarget(layer);int w=0,h=0;engineOutputSize(base.load(),w,h);
        renderAppliedScale=w?float(graphicsSceneWidth.load())/w:-1;
        if(adjusted){renderScaleStatus=std::abs(graphicsSceneWidth.load()-c.width)<=2&&std::abs(graphicsSceneHeight.load()-c.height)<=2?1:-2;
            __android_log_print(ANDROID_LOG_INFO,"vovotool","Engine scene target %dx%d, output %dx%d, native scale %.5f FSR %.5f",graphicsSceneWidth.load(),graphicsSceneHeight.load(),w,h,read<float>(layer+offsets().layerScale),gain);}
    }
}
void updateGraphics(P b);
void postProcessUpdateHook(void* object,void* method){
    const P b=base.load();
    updateGraphics(b);
    if(b)updateUidVisibility(b);
    P layer=reinterpret_cast<P>(object);auto c=graphicsConfiguration();
    if(c.path==3)particleResolution::update(layer,c);
    if(c.path!=2){realPostProcessUpdate(object,method);return;}
    static int64_t lastRequest=0;
    if(graphicsVerified&&mainSceneLayer(layer)){
        recordSceneTarget(layer);
        if(c.active&&c.resolution&&nowMs()-lastRequest>1000&&
           (std::abs(graphicsSceneWidth.load()-c.width)>2||std::abs(graphicsSceneHeight.load()-c.height)>2)){
            write<uint8_t>(layer+offsets().layerRefresh,1);lastRequest=nowMs();
        }
    }
    realPostProcessUpdate(object,method);
}
void prepareSceneHook(void* object,void* context){
    P layer=reinterpret_cast<P>(object);auto c=graphicsConfiguration();
    bool adjusted=c.path==2&&graphicsVerified&&c.active&&c.resolution&&mainSceneLayer(layer);
    int oldW=0,oldH=0;float oldScale=1,oldRatio=1;
    if(adjusted){
        oldW=read<int>(layer+offsets().layerWidth);oldH=read<int>(layer+offsets().layerHeight);oldScale=read<float>(layer+offsets().layerScale);oldRatio=read<float>(layer+offsets().layerRatio);
        int w=read<int>(layer+offsets().layerOutputWidth),h=read<int>(layer+offsets().layerOutputHeight);
        write<int>(layer+offsets().layerWidth,c.width);write<int>(layer+offsets().layerHeight,c.height);
        if(w>0&&h>0){float scale=float(c.height)/h;write<float>(layer+offsets().layerScale,scale);write<float>(layer+offsets().layerRatio,(float(c.width)/w)/scale);}
    }
    realPrepareScene(object,context);
    if(adjusted){write<int>(layer+offsets().layerWidth,oldW);write<int>(layer+offsets().layerHeight,oldH);write<float>(layer+offsets().layerScale,oldScale);write<float>(layer+offsets().layerRatio,oldRatio);}
}
void screenResolutionHook(int w,int h,bool fullscreen,int refresh){
    auto c=graphicsConfiguration();
    if(c.active&&c.resolution&&c.path==3){w=c.width;h=c.height;}
    realSetResolution(w,h,fullscreen,refresh);
}
void updateResolution(P b, const GraphicsConfig& c) {
    int w=0,h=0;engineOutputSize(b,w,h);
    if(c.active&&c.resolution&&c.path==3&&realSetResolution&&w>0&&h>0){
        if(w==c.width&&h==c.height){if(nativeResolutionStatus!=1){nativeResolutionStatus=1;__android_log_print(ANDROID_LOG_INFO,"vovotool_photo","Native Screen resolution applied %dx%d",w,h);}}
        else if(nativeResolutionRequests==0){nativeResolutionRequests++;nativeResolutionStatus=2;
            __android_log_print(ANDROID_LOG_INFO,"vovotool_photo","Request native Screen resolution %dx%d -> %dx%d",w,h,c.width,c.height);
            realSetResolution(c.width,c.height,true,0);
        }
    }
}
