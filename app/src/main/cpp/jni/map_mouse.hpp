#pragma once

extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_mapMouseState(JNIEnv* env,jclass){
    jint values[]={mapMouseStatus.load(),static_cast<jint>(mapMouseFrames.load()),static_cast<jint>(mapMouseConverted.load()),
        static_cast<jint>(mapMouseDowns.load()),static_cast<jint>(mapMouseUps.load()),static_cast<jint>(mapRealTouchFrames.load())};
    jintArray result=env->NewIntArray(6);env->SetIntArrayRegion(result,0,6,values);return result;
}
