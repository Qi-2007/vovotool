#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureGraphics(JNIEnv*,jclass,jboolean active,jboolean resolution,jint w,jint h,jint nw,jint nh,jint fps,jboolean effects,jint vegetation,jint path){
    GraphicsConfig c;c.active=active;c.resolution=resolution;c.effects=effects;c.nativeWidth=nw;c.nativeHeight=nh;c.width=w;c.height=h;c.fps=fps;c.vegetation=vegetation;
    if(nw<1280||nh<720||nw>8192||nh>8192)c.active=false;
    if(w<1280||h<720||w>nw||h>nh||w%4||h%4||std::abs((float(w)/h)/(float(nw)/nh)-1)>.1f)c.resolution=false;
    if(fps!=0&&fps!=30&&fps!=45&&fps!=60&&fps!=90&&fps!=120&&fps!=144&&fps!=165)c.fps=0;
    c.vegetation=std::clamp(int(vegetation),10,100);
    c.path=std::clamp(int(path),0,3);
    std::lock_guard<std::mutex> lock(graphicsMutex);graphicsRequested=c;graphicsConfigured=true;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_graphicsState(JNIEnv* env,jclass){
    std::lock_guard<std::mutex> lock(graphicsMutex);
    jint values[]={graphicsError.load(),graphicsVerified?1:0,graphicsFrozen?1:0,graphicsApplied.active?1:0,
        graphicsFrozen&&!(graphicsApplied==graphicsRequested)?1:0,graphicsHooks.load(),graphicsWidth.load(),graphicsHeight.load(),graphicsFps.load(),
        static_cast<jint>(graphicsSwaps.load()),static_cast<jint>(graphicsImages.load()),static_cast<jint>(graphicsFrames.load()),static_cast<jint>(graphicsAreas.load()),static_cast<jint>(graphicsViews.load()),static_cast<jint>(graphicsScissors.load()),static_cast<jint>(graphicsQuality.load()),static_cast<jint>(graphicsFailures.load()),graphicsApplied.vegetation,graphicsApplied.effects?1:0,graphicsApplied.resolution?1:0,static_cast<jint>(graphicsEffectImages.load())};
    jintArray result=env->NewIntArray(21);env->SetIntArrayRegion(result,0,21,values);return result;
}
