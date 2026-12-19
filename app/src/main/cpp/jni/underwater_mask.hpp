#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureUnderwaterMask(JNIEnv*,jclass,jboolean disable){
    underwaterMask::disabled=disable;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_underwaterMaskState(JNIEnv* env,jclass){
    const jint values[]={underwaterMask::status.load(),underwaterMask::disabled?1:0};
    jintArray result=env->NewIntArray(2);
    if(result)env->SetIntArrayRegion(result,0,2,values);
    return result;
}
