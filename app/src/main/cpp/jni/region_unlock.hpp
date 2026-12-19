#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureRegionUnlock(JNIEnv*,jclass,jboolean allowed,jlong token){
    requestRegionUnlock(allowed,token);
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_regionUnlockState(JNIEnv* env,jclass){
    jint values[]={regionUnlockStatus.load(),regionUnlockRequests.load(),regionUnlockValues[0].load(),regionUnlockValues[1].load(),regionUnlockValues[2].load()};
    jintArray result=env->NewIntArray(5);env->SetIntArrayRegion(result,0,5,values);return result;
}
