#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureTeleport(JNIEnv*,jclass,jboolean active){
    teleport::requested=active;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_teleportState(JNIEnv* env,jclass){
    jint values[]={teleport::status.load(),teleport::requested?1:0,teleport::animations.load(),
                   teleport::fades.load(),teleport::delays.load()};
    jintArray result=env->NewIntArray(5);
    if(result)env->SetIntArrayRegion(result,0,5,values);
    return result;
}
