#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureFog(JNIEnv*,jclass,jboolean active){
    fogDisabled=active;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_fogState(JNIEnv* env,jclass){
    jint values[]={fogStatus.load(),fogDisabled?1:0,
        static_cast<jint>(fogCalls.load()),static_cast<jint>(fogCleared.load())};
    jintArray result=env->NewIntArray(4);env->SetIntArrayRegion(result,0,4,values);return result;
}
