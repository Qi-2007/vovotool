#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureExpedition(JNIEnv*,jclass,jboolean active){expeditionEnabled=active;}
extern "C" JNIEXPORT jboolean JNICALL Java_com_qi_vovotool_NativeBridge_expeditionKey(JNIEnv*,jclass,jboolean down){
    if(!down){expeditionKeyHeld=false;return true;}
    if(!expeditionVerified||!enabled||!expeditionEnabled||stage!=2||!windowFocused)return false;
    if(!expeditionKeyHeld.exchange(true))requestExpedition();
    return true;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_expeditionState(JNIEnv* env,jclass){
    int status=expeditionVerified?expeditionStatus.load():-6;
    if(status==0&&!mapExpedition::ready)status=-7;
    jint values[]={status,expeditionEnabled.load()?1:0,static_cast<jint>(expeditionRequests.load()),static_cast<jint>(expeditionDispatches.load()),static_cast<jint>(expeditionOpened.load()),static_cast<jint>(expeditionRejected.load())};
    jintArray result=env->NewIntArray(6);env->SetIntArrayRegion(result,0,6,values);return result;
}
