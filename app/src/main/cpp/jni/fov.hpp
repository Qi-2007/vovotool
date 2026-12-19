#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureFov(JNIEnv*,jclass,jboolean active,jfloat value,jboolean preserveAim){
    fovEnabled=active;fovPreserveAim=preserveAim;
    if(std::isfinite(value)&&value>=15.f&&value<=170.f)fovValue=value;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_fovState(JNIEnv* env,jclass){
    jint values[]={fovStatus.load(),fovEnabled?1:0,static_cast<jint>(fovValue.load()*1000),fovPreserveAim?1:0,
        static_cast<jint>(fovSetterCalls.load()),static_cast<jint>(fovSetterOverrides.load()),
        static_cast<jint>(fovApplyCalls.load()),static_cast<jint>(fovApplyOverrides.load())};
    jintArray result=env->NewIntArray(8);env->SetIntArrayRegion(result,0,8,values);return result;
}
