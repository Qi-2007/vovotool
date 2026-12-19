#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureCameraCollision(JNIEnv*,jclass,jboolean disabled){
    cameraCollision::disabled=disabled;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_cameraCollisionState(JNIEnv* env,jclass){
    const jint values[]={cameraCollision::status.load(),cameraCollision::disabled?1:0};
    jintArray result=env->NewIntArray(2);
    if(result)env->SetIntArrayRegion(result,0,2,values);
    return result;
}
