#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureAvatarSwitch(JNIEnv*,jclass,jboolean active){avatarSwitchEnabled=active;}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_avatarSwitchState(JNIEnv* env,jclass){
    jint values[]={avatarSwitchStatus.load(),avatarSwitchEnabled?1:0,static_cast<jint>(avatarSwitchCalls.load()),static_cast<jint>(avatarSwitchOverrides.load()),static_cast<jint>(avatarSwitchAccepted.load()),avatarSwitchLastFail.load(),static_cast<jint>(avatarSwitchMessages.load()),avatarSwitchMessageFail.load(),avatarSwitchMessageCaller.load(),static_cast<jint>(avatarSwitchRetCalls.load()),avatarSwitchRetCode.load(),avatarSwitchRetCaller.load(),static_cast<jint>(avatarSwitchRequests.load()),static_cast<jint>(avatarSwitchSent.load())};
    jintArray result=env->NewIntArray(14);env->SetIntArrayRegion(result,0,14,values);return result;
}

extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_avatarSwitchTraceState(JNIEnv* env,jclass){
    jint values[14]={avatarSwitchTraceMask.load(),avatarSwitchTraceReason.load()};
    values[12]=avatarSwitchToastCaller.load();values[13]=static_cast<jint>(avatarSwitchToasts.load());
    for(int i=0;i<10;i++)values[i+2]=static_cast<jint>(avatarSwitchExitCounts[i].load());
    jintArray result=env->NewIntArray(14);env->SetIntArrayRegion(result,0,14,values);return result;
}
