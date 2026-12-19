#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureDaily(JNIEnv*,jclass,jboolean active){dailyEnabled=active;}
extern "C" JNIEXPORT jboolean JNICALL Java_com_qi_vovotool_NativeBridge_dailyKey(JNIEnv*,jclass,jboolean down){
    if(!down){dailyKeyHeld=false;return true;}
    if(!dailyVerified||!enabled||!dailyEnabled||stage!=2||!windowFocused)return false;
    if(!dailyKeyHeld.exchange(true))requestDaily();
    return true;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_dailyState(JNIEnv* env,jclass){
    int status=dailyVerified?dailyStatus.load():-6;
    if(status==0&&!handbookDailyReady)status=-7;
    jint values[]={status,dailyEnabled.load()?1:0,static_cast<jint>(dailyRequests.load()),static_cast<jint>(dailyCalls.load()),static_cast<jint>(dailyConfirmed.load()),static_cast<jint>(dailyRejected.load())};
    jintArray result=env->NewIntArray(6);env->SetIntArrayRegion(result,0,6,values);return result;
}
