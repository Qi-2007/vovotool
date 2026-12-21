#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureClimbRecenter(JNIEnv*,jclass,jboolean disabled){
    climbRecenter::disabled=disabled;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_climbRecenterState(JNIEnv* env,jclass){
    const jint values[]={climbRecenter::status.load(),climbRecenter::disabled?1:0};
    jintArray result=env->NewIntArray(2);
    if(result)env->SetIntArrayRegion(result,0,2,values);
    return result;
}
