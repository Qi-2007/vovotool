#pragma once

bool pcModeLocked(){return focusGuard&&enabled&&stage==2&&applied&&read<int>(manager+offsets().device,-1)==1&&read<int>(input+offsets().inputMode,-1)==2;}
void deviceSetterHook(void* self,int device,bool refresh,void* method){
    deviceRequests++;lastDevice=device;
    if(reinterpret_cast<P>(self)==manager&&device!=1&&pcModeLocked()){
        blockedDevices++;log("Automatic non-PC UI device change suppressed");return;
    }
    originalDeviceSetter(self,device,refresh,method);
}
bool modeSwitchHook(void* self,int device,int mode,void* method){
    modeRequests++;lastDevice=device;lastMode=mode;
    lastSwitchCaller=static_cast<int>(reinterpret_cast<P>(__builtin_return_address(0))-base.load());
    if(reinterpret_cast<P>(self)==input&&pcModeLocked()&&(device!=1||mode!=2||nowMs()<focusWarmUntil)){
        blockedModes++;
        __android_log_print(ANDROID_LOG_INFO,"vovotool","Automatic input/UI rebuild suppressed: device=%d mode=%d caller=0x%x",device,mode,lastSwitchCaller.load());
        return false;
    }
    __android_log_print(ANDROID_LOG_INFO,"vovotool","Native input/UI switch: device=%d mode=%d caller=0x%x",device,mode,lastSwitchCaller.load());
    return originalModeSwitch(self,device,mode,method);
}
