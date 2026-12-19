#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configure(JNIEnv* env,jclass,jboolean active,jfloat scale,jboolean capture,jint port,jstring token,jfloat gain){
    enabled=active;captureEnabled=capture;
    if(std::isfinite(scale)&&scale>=0.0001f&&scale<=2)mouseScale=scale;
    configureTouchpad(env, port, token, gain);
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_state(JNIEnv* env,jclass){
    jint values[]={stage.load(),inputMode.load(),cursor.load(),enabled.load()?1:0,static_cast<jint>(ticks.load()),static_cast<jint>(mouseFrames.load()),static_cast<jint>(motionEvents.load()),static_cast<jint>(keyEvents.load()),static_cast<jint>(keyboardFrames.load()),static_cast<jint>(escapeDispatches.load())};
    jintArray result=env->NewIntArray(10);env->SetIntArrayRegion(result,0,10,values);return result;
}
