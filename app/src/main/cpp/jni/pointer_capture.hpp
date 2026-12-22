#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_setCaptureState(JNIEnv*,jclass,jboolean cap,jboolean focus){
    if(windowFocused.exchange(focus)!=static_cast<bool>(focus)){
        if(focus)focusWarmUntil=nowMs()+400;
        else gameNotice::cancel();
    }
    if(!focus){std::lock_guard<std::mutex> guard(keyMutex);heldKeys=pendingKeys=0;craftKeyHeld=false;dailyKeyHeld=false;expeditionKeyHeld=false;}
    if(captured.exchange(cap)!=static_cast<bool>(cap)){
        std::lock_guard<std::mutex> guard(inputMutex);relativeX=relativeY=scrollX=scrollY=0;buttons=pendingButtons=0;suppressUntil=nowMs()+150;
    }
}
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_motion(JNIEnv*,jclass,jfloat x,jfloat y,jfloat vertical,jfloat horizontal,jint mask){
    if(!captured||!captureEnabled||!windowFocused||!std::isfinite(x)||!std::isfinite(y))return;
    std::lock_guard<std::mutex> guard(inputMutex);
    relativeX+=x;relativeY+=y;scrollY+=vertical;scrollX+=horizontal;
    pendingButtons|=static_cast<unsigned>(mask)&~buttons;buttons=mask;motionEvents++;
}
