#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureDamageText(JNIEnv*,jclass,jboolean hide){
    damageText::hidden=hide;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_damageTextState(JNIEnv* env,jclass){
    const jint values[]={damageText::status.load(),damageText::hidden?1:0};
    jintArray result=env->NewIntArray(2);
    if(result)env->SetIntArrayRegion(result,0,2,values);
    return result;
}
