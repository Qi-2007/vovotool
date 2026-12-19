#pragma once

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configurePickup(JNIEnv* env,jclass,jobjectArray labels){
    PickupNames names;
    const int count=env->GetArrayLength(labels);
    for(int i=0;i<count;i++){
        auto label=static_cast<jstring>(env->GetObjectArrayElement(labels,i));
        if(!label)return;
        const auto chars=env->GetStringChars(label,nullptr);
        if(!chars){env->DeleteLocalRef(label);return;}
        names.emplace(chars,chars+env->GetStringLength(label));
        env->ReleaseStringChars(label,chars);
        env->DeleteLocalRef(label);
    }
    setPickupNames(std::move(names));
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_pickupState(JNIEnv* env,jclass){
    jint values[]={pickupStatus.load(),pickupAllowed.load(),pickupAttempts.load()};
    auto result=env->NewIntArray(3);env->SetIntArrayRegion(result,0,3,values);return result;
}
