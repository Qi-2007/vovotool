#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureCraft(JNIEnv*,jclass,jboolean active){craftEnabled=active;}
extern "C" JNIEXPORT jboolean JNICALL Java_com_qi_vovotool_NativeBridge_craftKey(JNIEnv*,jclass,jboolean down){
    if(!down){craftKeyHeld=false;return true;}
    if(!craftVerified||!enabled||!craftEnabled||stage!=2||!windowFocused)return false;
    if(!craftKeyHeld.exchange(true))requestCrafting();
    return true;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_craftState(JNIEnv* env,jclass){
    int status=craftVerified?craftStatus.load():-6;
    if(status==0&&!mapResin::ready)status=-7;
    jint values[]={status,craftEnabled.load()?1:0,static_cast<jint>(craftRequests.load()),static_cast<jint>(craftDispatches.load()),static_cast<jint>(craftOpened.load()),static_cast<jint>(craftRejected.load())};
    jintArray result=env->NewIntArray(6);env->SetIntArrayRegion(result,0,6,values);return result;
}
