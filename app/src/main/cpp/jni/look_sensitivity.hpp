#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_requestLookRefresh(JNIEnv*,jclass,jlong token){static jlong previous=0;if(token&&token!=previous){previous=token;lookRefreshRequested=true;}}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_lookState(JNIEnv* env,jclass){
    const P p=input;auto pack=[](float v){return std::isfinite(v)&&std::abs(v)<1000?jint(v*1000000):jint(-2147483647);};
    jint values[]={lookStatus.load(),lookFixes.load(),lookRecalculations.load(),lookWriter.load(),pack(read<float>(p+offsets().lookSourceX)),pack(read<float>(p+offsets().lookSourceY)),pack(read<float>(p+offsets().lookCacheX)),pack(read<float>(p+offsets().lookCacheY)),pack(read<float>(p+offsets().lookSpeed)),read<int>(p+offsets().inputMode,-1),lookVerified?1:0,lookRefreshRequested?1:0};
    jintArray result=env->NewIntArray(12);env->SetIntArrayRegion(result,0,12,values);return result;
}
