#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureUid(JNIEnv*,jclass,jboolean hide){uidRequested=hide;}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_uidState(JNIEnv* env,jclass){
    jint values[]={uidStatus.load(),uidRequested.load()?1:0,uidApplied.load()?1:0,static_cast<jint>(uidDiscoveries.load()),static_cast<jint>(uidWrites.load())};
    jintArray result=env->NewIntArray(5);env->SetIntArrayRegion(result,0,5,values);return result;
}
