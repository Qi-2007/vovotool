#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureClockSpeedup(JNIEnv*,jclass,jboolean enabled){
    clockSpeedup::requested=enabled;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_clockSpeedupState(JNIEnv* env,jclass){
    const jint values[]={clockSpeedup::status.load(),clockSpeedup::requested?1:0,clockSpeedup::completed.load()};
    jintArray result=env->NewIntArray(3);
    if(result)env->SetIntArrayRegion(result,0,3,values);
    return result;
}
