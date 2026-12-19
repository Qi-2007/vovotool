#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureBurstAnimation(JNIEnv*,jclass,jboolean active){
    burstAnimationEnabled=active;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_burstAnimationState(JNIEnv* env,jclass){
    jint values[]={burstAnimationStatus.load(),burstAnimationEnabled?1:0,
        static_cast<jint>(burstAnimationCalls.load()),static_cast<jint>(burstAnimationSkipped.load())};
    jintArray result=env->NewIntArray(4);env->SetIntArrayRegion(result,0,4,values);return result;
}
