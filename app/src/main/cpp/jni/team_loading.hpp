#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureTeamLoading(JNIEnv*,jclass,jboolean active){teamLoadingEnabled=active;}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_teamLoadingState(JNIEnv* env,jclass){
    jint values[]={teamLoadingStatus.load(),teamLoadingEnabled?1:0,static_cast<jint>(teamLoadingCalls.load()),
        static_cast<jint>(teamLoadingSkipped.load()),static_cast<jint>(teamLoadingWaiting.load()),teamLoadingDuration.load(),teamLoadingElapsed.load()};
    jintArray result=env->NewIntArray(7);env->SetIntArrayRegion(result,0,7,values);return result;
}
