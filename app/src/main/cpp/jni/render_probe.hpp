#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_requestRenderCapture(JNIEnv*,jclass,jlong token){renderprobe::request(token);}
extern "C" JNIEXPORT jstring JNICALL Java_com_qi_vovotool_NativeBridge_renderProbe(JNIEnv* env,jclass){return env->NewStringUTF(renderprobe::report().c_str());}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_renderState(JNIEnv* env,jclass){
    jint values[]={renderOutputWidth.load(),renderOutputHeight.load(),graphicsSceneWidth.load(),graphicsSceneHeight.load(),
        static_cast<jint>(renderGameScale.load()*1000000),static_cast<jint>(renderAppliedScale.load()*1000000),static_cast<jint>(renderScaleCalls.load()),renderScaleStatus.load(),
        renderReadbackWidth.load(),renderReadbackHeight.load(),static_cast<jint>(renderReadbacks.load()),static_cast<jint>(renderReadbackErrors.load())};
    jintArray result=env->NewIntArray(12);env->SetIntArrayRegion(result,0,12,values);return result;
}
