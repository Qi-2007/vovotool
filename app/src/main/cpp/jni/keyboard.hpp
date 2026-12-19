#pragma once

extern "C" JNIEXPORT jboolean JNICALL Java_com_qi_vovotool_NativeBridge_key(JNIEnv*,jclass,jint code,jboolean down){
    if(!enabled||stage!=2||!windowFocused)return false;
    unsigned mask=code==66?1:code==111?2:code==160?4:0;
    if(!mask)return false;
    std::lock_guard<std::mutex> guard(keyMutex);
    if(down){pendingKeys|=mask&~heldKeys;heldKeys|=mask;}else heldKeys&=~mask;
    keyEvents++;
    return true;
}
