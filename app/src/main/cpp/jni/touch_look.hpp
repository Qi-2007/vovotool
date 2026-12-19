#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_noteTouch(JNIEnv*,jclass,jint action){
    touchLookUntil=action==3?0:nowMs()+150;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_touchLookState(JNIEnv* env,jclass){
    jint values[]={touchLookStatus.load(),static_cast<jint>(touchLookCalls.load()),static_cast<jint>(touchLookCorrections.load())};
    jintArray result=env->NewIntArray(3);env->SetIntArrayRegion(result,0,3,values);return result;
}
