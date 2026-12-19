#pragma once

extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_photoState(JNIEnv* env,jclass){
    jint values[]={photoStatus.load(),photoRequests.load(),photoReads.load(),photoAdjusted.load(),photoWidth.load(),photoHeight.load(),photoReadWidth.load(),photoReadHeight.load(),photoTextureWidth.load(),photoTextureHeight.load()};
    jintArray result=env->NewIntArray(10);env->SetIntArrayRegion(result,0,10,values);return result;
}
