#pragma once

extern "C" JNIEXPORT jlong JNICALL Java_com_qi_vovotool_NativeBridge_queueGameNotice(
        JNIEnv* env,jclass,jstring message){
    if(!message)return 0;
    const jsize length=env->GetStringLength(message);
    if(length<=0||length>static_cast<jsize>(gameNotice::maxLength))return 0;
    jchar chars[gameNotice::maxLength];
    env->GetStringRegion(message,0,length,chars);
    if(env->ExceptionCheck())return 0;
    return static_cast<jlong>(gameNotice::enqueue(std::u16string(chars,chars+length)));
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_qi_vovotool_NativeBridge_takeGameNoticeFallback(
        JNIEnv*,jclass,jlong ticket){
    return gameNotice::take(ticket);
}
