#include "lsposed_native.hpp"
#include "profile.hpp"
#include "protocol.hpp"
#include <jni.h>
#include <cstdio>
#include <android/log.h>
#include <arpa/inet.h>
#include <link.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <unistd.h>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_set>
#include "render_probe.hpp"

namespace {
using P=uintptr_t;
std::atomic<P> base{0};
std::atomic<int> stage{0},cursor{1000},inputMode{-1};
std::atomic<bool> enabled{false},captureEnabled{true},captured{false},windowFocused{false};
std::atomic<float> mouseScale{0.02f};
std::atomic<unsigned long> ticks{0},mouseFrames{0},motionEvents{0};
std::atomic<unsigned long> keyEvents{0},keyboardFrames{0};
std::atomic<unsigned long> escapeDispatches{0};
std::atomic<int64_t> suppressUntil{0};
HookFunction hookFunction=nullptr;
void(*originalTick)(void*,void*)=nullptr;
void(*originalMouse)(void*,void*,void*)=nullptr;
void(*originalKeyboard)(void*,void*,void*)=nullptr;
bool(*originalEscapeRoute)(void*,void*)=nullptr;
void(*originalDeviceSetter)(void*,int,bool,void*)=nullptr;
bool(*originalModeSwitch)(void*,int,int,void*)=nullptr;
std::atomic<bool> focusGuard{true};
std::atomic<int64_t> focusWarmUntil{0};
std::atomic<unsigned long> applyCalls{0},deviceRequests{0},modeRequests{0},blockedDevices{0},blockedModes{0};
std::atomic<int> lastDevice{-1},lastMode{-1},lastSwitchCaller{0};
using DeviceSetter=void(*)(void*,int,bool,void*);
using ControllerSetter=void(*)(void*,bool,void*);
using MapsSetter=void(*)(void*,int,void*);
std::mutex inputMutex,proxyMutex,installMutex,keyMutex;
unsigned heldKeys=0,pendingKeys=0;
constexpr int specialKeyCodes[]={13,27,271}; // Unity/Rewired Return, Escape, KeypadEnter.
float relativeX=0,relativeY=0,scrollY=0,scrollX=0;
unsigned buttons=0,pendingButtons=0;
int udp=-1; sockaddr_in endpoint{}; ProxyPacket packet{};
int64_t lastProxy=0;
bool applied=false;
bool inputBaselineSaved=false;
int64_t inputApplyRetryAt=0;
P manager=0,input=0,binding=0,platform=0,keyboard=0,mouse=0,mouseSource=0,keyboardSource=0;
struct Baseline { int device=0,mode=0; uint8_t disableKeyboard=1,disableMouse=1,keyboard=0,mouse=0; } baseline;
int64_t nowMs(){return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void log(const char* s){__android_log_write(ANDROID_LOG_INFO,"vovotool",s);}
P clean(P p){return p&0x00ffffffffffffffULL;}
bool readMemory(P p,void* dst,size_t n){
    if(clean(p)<4096)return false;
    iovec local{dst,n},remote{reinterpret_cast<void*>(clean(p)),n};
    return process_vm_readv(getpid(),&local,1,&remote,1,0)==static_cast<ssize_t>(n);
}
template<class T>T read(P p,T fallback={}){T v;return readMemory(p,&v,sizeof(v))?v:fallback;}
template<class T>void write(P p,T value){std::memcpy(reinterpret_cast<void*>(clean(p)),&value,sizeof(value));}
bool classIs(P object,const char* name){
    P klass=read<P>(object);char actual[80]{};
    const size_t length=std::strlen(name)+1;
    const P text=read<P>(klass+offsets().className);
    return length<sizeof(actual)&&readMemory(text,actual,length)&&std::memcmp(actual,name,length)==0;
}
#include "feature_pins.hpp"
#include "uid_visibility.hpp"
#include "crafting.hpp"
#include "expedition.hpp"
#include "daily_claim.hpp"
#include "handbook_daily.hpp"
#include "graphics.hpp"
#include "fov.hpp"
#include "event_camera.hpp"
#include "fog.hpp"
#include "photo.hpp"
#include "look_sensitivity.hpp"
#include "touch_look.hpp"
#include "map_mouse.hpp"
#include "team_loading.hpp"
#include "teleport_animation.hpp"
#include "avatar_fade.hpp"
#include "avatar_switch.hpp"
#include "region_unlock.hpp"
#include "auto_pickup.hpp"
bool ready(P b){
    P root=read<P>(b+profile::active->singletonRoot);
    if(!root)return false;
    P m=read<P>(root+offsets().rootManager),i=read<P>(root+offsets().rootInput),v=read<P>(root+offsets().rootConfig),objA=read<P>(root+offsets().rootSources);
    if(!classIs(m,gameClasses().manager)||!classIs(i,gameClasses().input)||!classIs(v,"ConfigVars")||!objA)return false;
    P p=read<P>(v+offsets().configPlatform),bind=read<P>(i+offsets().inputBinding),k=read<P>(root+offsets().rootKeyboard),mou=read<P>(objA+offsets().sourcesMouse);
    if(!classIs(p,"PlatformVars")||!classIs(bind,gameClasses().binding)||!classIs(k,"Keyboard")||!classIs(mou,"Mouse"))return false;
    P source=read<P>(mou+offsets().mouseSource),keys=read<P>(k+offsets().keyboardSource);
    if(!classIs(source,"UnityUnifiedMouseSource")||!classIs(keys,"UnityUnifiedKeyboardSource")||!classIs(read<P>(bind+offsets().bindingPlayer),"Player"))return false;
    manager=m;input=i;binding=bind;platform=p;keyboard=k;mouse=mou;mouseSource=source;keyboardSource=keys;return true;
}
void apply(P b){
    if(!applied&&nowMs()<inputApplyRetryAt)return;
    applyCalls++;
    if(!applied){
        if(!inputBaselineSaved){
            baseline={read<int>(manager+offsets().device),read<int>(input+offsets().inputMode),read<uint8_t>(platform+offsets().disableKeyboard),read<uint8_t>(platform+offsets().disableMouse),read<uint8_t>(keyboard+offsets().controllerEnabled),read<uint8_t>(mouse+offsets().controllerEnabled)};
            inputBaselineSaved=true;
        }
        // A main page created for mobile retains its controls and cursor policy
        // if we only change device/mode fields. Explicit activation in-world
        // must use the complete native transition before locking PC mode.
        if(contextPageIs(topUiContext(),u"InLevelMainPage")){
            if(!originalModeSwitch((void*)input,1,2,nullptr)){
                inputApplyRetryAt=nowMs()+1000;stage=1;log("Waiting for native in-world PC transition");return;
            }
            if(!ready(b)){stage=1;return;}
            log("Explicit in-world PC activation completed through native UI transition");
        }
    }
    write<uint8_t>(platform+offsets().disableKeyboard,0);write<uint8_t>(platform+offsets().disableMouse,0);
    auto setController=reinterpret_cast<ControllerSetter>(b+profile::active->setController);
    setController(reinterpret_cast<void*>(keyboard),true,nullptr);
    setController(reinterpret_cast<void*>(mouse),true,nullptr);
    originalDeviceSetter(reinterpret_cast<void*>(manager),1,true,nullptr);
    write<int>(input+offsets().inputMode,2);
    reinterpret_cast<MapsSetter>(b+profile::active->selectMaps)(reinterpret_cast<void*>(binding),2,nullptr);
    applied=true;stage=2;log("PC UI and Rewired keyboard/mouse rule set applied");
}
void restore(P b){
    if(!applied)return;
    write<int>(input+offsets().inputMode,baseline.mode);
    reinterpret_cast<MapsSetter>(b+profile::active->selectMaps)(reinterpret_cast<void*>(binding),baseline.mode,nullptr);
    originalDeviceSetter(reinterpret_cast<void*>(manager),baseline.device,true,nullptr);
    reinterpret_cast<ControllerSetter>(b+profile::active->setController)(reinterpret_cast<void*>(keyboard),baseline.keyboard!=0,nullptr);
    reinterpret_cast<ControllerSetter>(b+profile::active->setController)(reinterpret_cast<void*>(mouse),baseline.mouse!=0,nullptr);
    write<uint8_t>(platform+offsets().disableKeyboard,baseline.disableKeyboard);write<uint8_t>(platform+offsets().disableMouse,baseline.disableMouse);
    restoreLookFactors();applied=false;inputBaselineSaved=false;inputApplyRetryAt=0;stage=3;captured=false;log("Runtime input baseline restored");
}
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
void heartbeat(){
    const auto now=nowMs();if(now-lastProxy<100)return;lastProxy=now;
    std::lock_guard<std::mutex> guard(proxyMutex);
    if(udp<0||endpoint.sin_port==0)return;
    packet.sequence++;
    packet.enabled=enabled&&applied&&captureEnabled&&captured&&windowFocused&&cursor==-1?1:0;
    sendto(udp,&packet,sizeof(packet),MSG_DONTWAIT,reinterpret_cast<sockaddr*>(&endpoint),sizeof(endpoint));
}
bool escapeRouteHook(void* self,void* method){
    const P caller=reinterpret_cast<P>(__builtin_return_address(0));
    // Only the main-page Cancel action's branch uses the shared in-game Back path.
    // Other callers retain the actual controller-mode result and its side effects.
    if(enabled&&stage==2&&windowFocused&&inputMode==2&&reinterpret_cast<P>(self)==input&&
       caller==base.load()+profile::active->escapeRouteCall+4){
        escapeDispatches++;
        log("Escape action routed to the original in-game Back handler");
        return true;
    }
    return originalEscapeRoute(self,method);
}
void tickHook(void* self,void* method){
    originalTick(self,method);ticks++;
    static thread_local bool entered=false;if(entered)return;
    entered=true;
    const P b=base.load();
    try {
        if(b){
            updateGraphics(b);
            updateAvatarFade(b);
        }
        if(b&&ready(b)&&reinterpret_cast<P>(self)==manager){
            if(enabled){if(!applied||read<int>(manager+offsets().device)!=1||read<int>(input+offsets().inputMode)!=2)apply(b);}
            else if(applied)restore(b);
            else if(stage==1)stage=4;
            updateLookFactors();
            cursor=effectiveCursor(read<int>(manager+offsets().cursor,1000));inputMode=read<int>(input+offsets().inputMode,-1);
            updateUidVisibility(b);
            updateCrafting(b);
            updateExpedition(b);
            updateDaily(b);
            updateHandbookClose(b);
            updateRegionUnlock(b);
            updatePickup(b);
            heartbeat();
        }
    }catch(...){enabled=false;stage=-3;log("Native input call failed; module disabled for this process");}
    entered=false;
}
void mouseHook(void* self,void* data,void* method){
    originalMouse(self,data,method);
    if(!enabled||!applied||reinterpret_cast<P>(self)!=mouseSource)return;
    const P axes=read<P>(reinterpret_cast<P>(data)+offsets().inputAxes);
    if(!classIs(axes,"Single[]")||read<int>(axes+offsets().arrayLength)!=4)return;
    mouseFrames++;
    float values[4]{};if(!readMemory(axes+offsets().arrayData,values,sizeof(values)))return;
    if(captureEnabled&&captured&&windowFocused&&cursor==-1){
        std::lock_guard<std::mutex> guard(inputMutex);
        values[0]=relativeX;values[1]=relativeY;values[2]=scrollY;values[3]=scrollX;
        relativeX=relativeY=scrollY=scrollX=0;
        P buttonsArray=read<P>(reinterpret_cast<P>(data)+offsets().inputButtons);
        if(classIs(buttonsArray,"Boolean[]")&&read<int>(buttonsArray+offsets().arrayLength)==7){
            const unsigned current=buttons|pendingButtons;pendingButtons=0;
            for(unsigned n=0;n<7;n++)write<uint8_t>(buttonsArray+offsets().arrayData+n,(current>>n)&1);
        }
        write<float>(axes+offsets().arrayData+2*sizeof(float),values[2]);write<float>(axes+offsets().arrayData+3*sizeof(float),values[3]);
    }else if(nowMs()<suppressUntil){values[0]=values[1]=0;}
    const float scale=mouseScale.load();
    for(unsigned n=0;n<2;n++)if(std::isfinite(values[n]))write<float>(axes+offsets().arrayData+n*4,values[n]*scale);
}
void keyboardHook(void* self,void* data,void* method){
    originalKeyboard(self,data,method);
    if(!enabled||!applied||reinterpret_cast<P>(self)!=keyboardSource)return;
    P keys=read<P>(reinterpret_cast<P>(data)+offsets().inputButtons),map=read<P>(keyboard+offsets().keyboardMap);
    if(!classIs(keys,"Boolean[]")||!classIs(map,"Int32[]"))return;
    int count=read<int>(keys+offsets().arrayLength),length=read<int>(map+offsets().arrayLength);
    if(count!=132||length<=271||length>512)return;
    std::lock_guard<std::mutex> guard(keyMutex);
    if(!windowFocused){heldKeys=pendingKeys=0;}
    const unsigned pressed=heldKeys|pendingKeys;
    pendingKeys=0;
    for(unsigned n=0;n<3;n++){
        int index=read<int>(map+offsets().arrayData+specialKeyCodes[n]*4,-1);
        if(index>=0&&index<count)write<uint8_t>(keys+offsets().arrayData+index,(pressed>>n)&1);
    }
    keyboardFrames++;
}
void install(P address){
    std::lock_guard<std::mutex> guard(installMutex);
    if(base||!hookFunction)return;
    base=address;stage=1;
    const bool corePins=pinsMatch(address,profile::active->corePins);
    craftVerified=pinsMatch(address,profile::active->craftPins);
    dailyVerified=pinsMatch(address,profile::active->dailyPins);
    expeditionVerified=pinsMatch(address,profile::active->expeditionPins);
    pickupStatus=pinsMatch(address,profile::active->pickupPins)?1:-1;
    bool coreHooks=false;
    if(corePins){
        auto hook=[&](uintptr_t rva,void* replace,void** original){
            return hookFunction((void*)(address+rva),replace,original)==0;
        };
        bool ok=true;
        ok=hook(profile::active->setDevice,(void*)deviceSetterHook,(void**)&originalDeviceSetter)&&ok;
        ok=hook(profile::active->switchInputMode,(void*)modeSwitchHook,(void**)&originalModeSwitch)&&ok;
        ok=hook(profile::active->escapeRoutePredicate,(void*)escapeRouteHook,(void**)&originalEscapeRoute)&&ok;
        ok=hook(profile::active->mouseUpdate,(void*)mouseHook,(void**)&originalMouse)&&ok;
        ok=hook(profile::active->keyboardUpdate,(void*)keyboardHook,(void**)&originalKeyboard)&&ok;
        coreHooks=ok;
    }
    installPhoto(address);
    installGraphics(address);
    installFov(address);
    installBurstAnimation(address);
    installFog(address);
    installUid(address);
    installLookFactors(address);
    installTouchLook(address);
    installMapMouse(address);
    installAvatarFade(address);
    installTeamLoading(address);
    installHandbookDaily(address);
    teleport::installHooks(address);
    installAvatarSwitch(address);
    installRegionUnlock(address);
    if(corePins&&coreHooks&&hookFunction((void*)(address+profile::active->tick),(void*)tickHook,(void**)&originalTick)==0){
        log("Native hooks installed for pinned 7.3 ARM64 library (core ready)");
    }else{
        stage=corePins?-2:-1;
        if(!corePins)log("Core 7.3 pin validation failed; independent hooks unaffected");
        else if(!coreHooks)log("Core 7.3 hook installation failed; independent hooks unaffected");
        else log("Core 7.3 tick hook failed; independent hooks unaffected");
    }
}
bool matchesBuild(const dl_phdr_info& info,const profile::Profile& config){
    for(size_t i=0;i<info.dlpi_phnum;i++){
        const auto& segment=info.dlpi_phdr[i];
        if(segment.p_type!=PT_NOTE)continue;
        P pos=info.dlpi_addr+segment.p_vaddr;
        const P end=pos+segment.p_memsz;
        while(pos<end&&end-pos>=sizeof(Elf64_Nhdr)){
            Elf64_Nhdr note{};
            if(!readMemory(pos,&note,sizeof(note)))return false;
            pos+=sizeof(note);
            const P desc=pos+((P(note.n_namesz)+3)&~P(3));
            const P next=desc+((P(note.n_descsz)+3)&~P(3));
            if(next>end)break;
            if(note.n_type==NT_GNU_BUILD_ID&&note.n_namesz==4&&note.n_descsz==sizeof(config.buildId)){
                char vendor[4];unsigned char id[sizeof(config.buildId)];
                if(readMemory(pos,vendor,4)&&!std::memcmp(vendor,"GNU",4)&&readMemory(desc,id,sizeof(id)))
                    return !std::memcmp(id,config.buildId,sizeof(id));
            }
            pos=next;
        }
    }
    return false;
}
int findModule(dl_phdr_info* info,size_t,void*){
    const char* name=info->dlpi_name;
    if(!name||!std::strstr(name,"libyuanshen.so"))return 0;
    if(!matchesBuild(*info,*profile::active)){
        stage=-1;log("Unsupported game library Build ID, skipping native hooks");return 1;
    }
    install(info->dlpi_addr);return 1;
}
void loaded(const char* name,void*){if(name&&std::strstr(name,"libyuanshen.so"))dl_iterate_phdr(findModule,nullptr);}
}

extern "C" __attribute__((visibility("default"),used)) ModuleLoaded native_init(const NativeAPIEntries* api){
    if(!api||!api->hook_func)return nullptr;
    char process[128]{};
    FILE* cmd=std::fopen("/proc/self/cmdline","rb");
    if(!cmd)return nullptr;
    const size_t size=std::fread(process,1,sizeof(process)-1,cmd);
    std::fclose(cmd);
    const auto* config=size?profile::forPackage(process):nullptr;
    if(!config)return nullptr;
    profile::active=config;
    __android_log_print(ANDROID_LOG_INFO,"vovotool","Profile %s %s",config->packageName,config->version);
    hookFunction=api->hook_func;dl_iterate_phdr(findModule,nullptr);return loaded;
}
extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM*,void*){log("JNI loaded");return JNI_VERSION_1_6;}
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
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureRegionUnlock(JNIEnv*,jclass,jboolean allowed,jlong token){
    requestRegionUnlock(allowed,token);
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_regionUnlockState(JNIEnv* env,jclass){
    jint values[]={regionUnlockStatus.load(),regionUnlockRequests.load(),regionUnlockValues[0].load(),regionUnlockValues[1].load(),regionUnlockValues[2].load()};
    jintArray result=env->NewIntArray(5);env->SetIntArrayRegion(result,0,5,values);return result;
}
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configure(JNIEnv* env,jclass,jboolean active,jfloat scale,jboolean capture,jint port,jstring token,jfloat gain){
    enabled=active;captureEnabled=capture;
    if(std::isfinite(scale)&&scale>=0.0001f&&scale<=2)mouseScale=scale;
    std::lock_guard<std::mutex> guard(proxyMutex);
    endpoint={};
    if(port<=0||port>65535||!token)return;
    const char* text=env->GetStringUTFChars(token,nullptr);
    if(std::strlen(text)==32){
        bool valid=true;
        for(unsigned n=0;n<16;n++){char piece[3]={text[n*2],text[n*2+1],0};char* end=nullptr;unsigned long value=std::strtoul(piece,&end,16);if(end!=piece+2){valid=false;break;}packet.token[n]=value;}
        if(valid){
            endpoint.sin_family=AF_INET;endpoint.sin_addr.s_addr=htonl(INADDR_LOOPBACK);endpoint.sin_port=htons(port);
            if(udp<0)udp=socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC|SOCK_NONBLOCK,0);
            packet.gain=std::isfinite(gain)&&gain>=0.05f&&gain<=2?gain:0.25f;
        }
    }
    env->ReleaseStringUTFChars(token,text);
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_state(JNIEnv* env,jclass){
    jint values[]={stage.load(),inputMode.load(),cursor.load(),enabled.load()?1:0,static_cast<jint>(ticks.load()),static_cast<jint>(mouseFrames.load()),static_cast<jint>(motionEvents.load()),static_cast<jint>(keyEvents.load()),static_cast<jint>(keyboardFrames.load()),static_cast<jint>(escapeDispatches.load())};
    jintArray result=env->NewIntArray(10);env->SetIntArrayRegion(result,0,10,values);return result;
}
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_noteTouch(JNIEnv*,jclass,jint action){
    touchLookUntil=action==3?0:nowMs()+150;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_touchLookState(JNIEnv* env,jclass){
    jint values[]={touchLookStatus.load(),static_cast<jint>(touchLookCalls.load()),static_cast<jint>(touchLookCorrections.load())};
    jintArray result=env->NewIntArray(3);env->SetIntArrayRegion(result,0,3,values);return result;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_mapMouseState(JNIEnv* env,jclass){
    jint values[]={mapMouseStatus.load(),static_cast<jint>(mapMouseFrames.load()),static_cast<jint>(mapMouseConverted.load()),
        static_cast<jint>(mapMouseDowns.load()),static_cast<jint>(mapMouseUps.load()),static_cast<jint>(mapRealTouchFrames.load())};
    jintArray result=env->NewIntArray(6);env->SetIntArrayRegion(result,0,6,values);return result;
}
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_setCaptureState(JNIEnv*,jclass,jboolean cap,jboolean focus){
    if(windowFocused.exchange(focus)!=static_cast<bool>(focus)&&focus)focusWarmUntil=nowMs()+400;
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
extern "C" JNIEXPORT jboolean JNICALL Java_com_qi_vovotool_NativeBridge_key(JNIEnv*,jclass,jint code,jboolean down){
    if(!enabled||stage!=2||!windowFocused)return false;
    unsigned mask=code==66?1:code==111?2:code==160?4:0;
    if(!mask)return false;
    std::lock_guard<std::mutex> guard(keyMutex);
    if(down){pendingKeys|=mask&~heldKeys;heldKeys|=mask;}else heldKeys&=~mask;
    keyEvents++;
    return true;
}
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureUid(JNIEnv*,jclass,jboolean hide){uidRequested=hide;}
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureTeamLoading(JNIEnv*,jclass,jboolean active){teamLoadingEnabled=active;}
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureTeleport(JNIEnv*,jclass,jboolean active){
    teleport::requested=active;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_teleportState(JNIEnv* env,jclass){
    jint values[]={teleport::status.load(),teleport::requested?1:0,teleport::animations.load(),
                   teleport::fades.load(),teleport::delays.load()};
    jintArray result=env->NewIntArray(5);
    if(result)env->SetIntArrayRegion(result,0,5,values);
    return result;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_teamLoadingState(JNIEnv* env,jclass){
    jint values[]={teamLoadingStatus.load(),teamLoadingEnabled?1:0,static_cast<jint>(teamLoadingCalls.load()),
        static_cast<jint>(teamLoadingSkipped.load()),static_cast<jint>(teamLoadingWaiting.load()),teamLoadingDuration.load(),teamLoadingElapsed.load()};
    jintArray result=env->NewIntArray(7);env->SetIntArrayRegion(result,0,7,values);return result;
}
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureCraft(JNIEnv*,jclass,jboolean active){craftEnabled=active;}
extern "C" JNIEXPORT jboolean JNICALL Java_com_qi_vovotool_NativeBridge_craftKey(JNIEnv*,jclass,jboolean down){
    if(!down){craftKeyHeld=false;return true;}
    if(!craftVerified||!enabled||!craftEnabled||stage!=2||!windowFocused)return false;
    if(!craftKeyHeld.exchange(true))requestCrafting();
    return true;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_craftState(JNIEnv* env,jclass){
    jint values[]={craftVerified?craftStatus.load():-6,craftEnabled.load()?1:0,static_cast<jint>(craftRequests.load()),static_cast<jint>(craftDispatches.load()),static_cast<jint>(craftOpened.load()),static_cast<jint>(craftRejected.load())};
    jintArray result=env->NewIntArray(6);env->SetIntArrayRegion(result,0,6,values);return result;
}
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureDaily(JNIEnv*,jclass,jboolean active){dailyEnabled=active;}
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureExpedition(JNIEnv*,jclass,jboolean active){expeditionEnabled=active;}
extern "C" JNIEXPORT jboolean JNICALL Java_com_qi_vovotool_NativeBridge_expeditionKey(JNIEnv*,jclass,jboolean down){
    if(!down){expeditionKeyHeld=false;return true;}
    if(!expeditionVerified||!enabled||!expeditionEnabled||stage!=2||!windowFocused)return false;
    if(!expeditionKeyHeld.exchange(true))requestExpedition();
    return true;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_expeditionState(JNIEnv* env,jclass){
    jint values[]={expeditionVerified?expeditionStatus.load():-6,expeditionEnabled.load()?1:0,static_cast<jint>(expeditionRequests.load()),static_cast<jint>(expeditionDispatches.load()),static_cast<jint>(expeditionOpened.load()),static_cast<jint>(expeditionRejected.load())};
    jintArray result=env->NewIntArray(6);env->SetIntArrayRegion(result,0,6,values);return result;
}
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
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_uidState(JNIEnv* env,jclass){
    jint values[]={uidStatus.load(),uidRequested.load()?1:0,uidApplied.load()?1:0,static_cast<jint>(uidDiscoveries.load()),static_cast<jint>(uidWrites.load())};
    jintArray result=env->NewIntArray(5);env->SetIntArrayRegion(result,0,5,values);return result;
}
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureFocusGuard(JNIEnv*,jclass,jboolean active){focusGuard=active;}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_focusState(JNIEnv* env,jclass){
    jint values[]={static_cast<jint>(applyCalls.load()),static_cast<jint>(deviceRequests.load()),static_cast<jint>(modeRequests.load()),static_cast<jint>(blockedDevices.load()),static_cast<jint>(blockedModes.load()),lastDevice.load(),lastMode.load(),lastSwitchCaller.load(),focusGuard.load()?1:0};
    jintArray result=env->NewIntArray(9);env->SetIntArrayRegion(result,0,9,values);return result;
}
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureGraphics(JNIEnv*,jclass,jboolean active,jboolean resolution,jint w,jint h,jint nw,jint nh,jint fps,jboolean effects,jint vegetation,jint path){
    GraphicsConfig c;c.active=active;c.resolution=resolution;c.effects=effects;c.nativeWidth=nw;c.nativeHeight=nh;c.width=w;c.height=h;c.fps=fps;c.vegetation=vegetation;
    if(nw<1280||nh<720||nw>8192||nh>8192)c.active=false;
    if(w<1280||h<720||w>nw||h>nh||w%4||h%4||std::abs((float(w)/h)/(float(nw)/nh)-1)>.1f)c.resolution=false;
    if(fps!=0&&fps!=30&&fps!=45&&fps!=60&&fps!=90&&fps!=120&&fps!=144&&fps!=165)c.fps=0;
    c.vegetation=std::clamp(int(vegetation),10,100);
    c.path=std::clamp(int(path),0,3);
    std::lock_guard<std::mutex> lock(graphicsMutex);graphicsRequested=c;graphicsConfigured=true;
}
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_requestRenderCapture(JNIEnv*,jclass,jlong token){renderprobe::request(token);}
extern "C" JNIEXPORT jstring JNICALL Java_com_qi_vovotool_NativeBridge_renderProbe(JNIEnv* env,jclass){return env->NewStringUTF(renderprobe::report().c_str());}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_graphicsState(JNIEnv* env,jclass){
    std::lock_guard<std::mutex> lock(graphicsMutex);
    jint values[]={graphicsError.load(),graphicsVerified?1:0,graphicsFrozen?1:0,graphicsApplied.active?1:0,
        graphicsFrozen&&!(graphicsApplied==graphicsRequested)?1:0,graphicsHooks.load(),graphicsWidth.load(),graphicsHeight.load(),graphicsFps.load(),
        static_cast<jint>(graphicsSwaps.load()),static_cast<jint>(graphicsImages.load()),static_cast<jint>(graphicsFrames.load()),static_cast<jint>(graphicsAreas.load()),static_cast<jint>(graphicsViews.load()),static_cast<jint>(graphicsScissors.load()),static_cast<jint>(graphicsQuality.load()),static_cast<jint>(graphicsFailures.load()),graphicsApplied.vegetation,graphicsApplied.effects?1:0,graphicsApplied.resolution?1:0,static_cast<jint>(graphicsEffectImages.load())};
    jintArray result=env->NewIntArray(21);env->SetIntArrayRegion(result,0,21,values);return result;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_photoState(JNIEnv* env,jclass){
    jint values[]={photoStatus.load(),photoRequests.load(),photoReads.load(),photoAdjusted.load(),photoWidth.load(),photoHeight.load(),photoReadWidth.load(),photoReadHeight.load(),photoTextureWidth.load(),photoTextureHeight.load()};
    jintArray result=env->NewIntArray(10);env->SetIntArrayRegion(result,0,10,values);return result;
}
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_requestLookRefresh(JNIEnv*,jclass,jlong token){static jlong previous=0;if(token&&token!=previous){previous=token;lookRefreshRequested=true;}}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_lookState(JNIEnv* env,jclass){
    const P p=input;auto pack=[](float v){return std::isfinite(v)&&std::abs(v)<1000?jint(v*1000000):jint(-2147483647);};
    jint values[]={lookStatus.load(),lookFixes.load(),lookRecalculations.load(),lookWriter.load(),pack(read<float>(p+offsets().lookSourceX)),pack(read<float>(p+offsets().lookSourceY)),pack(read<float>(p+offsets().lookCacheX)),pack(read<float>(p+offsets().lookCacheY)),pack(read<float>(p+offsets().lookSpeed)),read<int>(p+offsets().inputMode,-1),lookVerified?1:0,lookRefreshRequested?1:0};
    jintArray result=env->NewIntArray(12);env->SetIntArrayRegion(result,0,12,values);return result;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_renderState(JNIEnv* env,jclass){
    jint values[]={renderOutputWidth.load(),renderOutputHeight.load(),graphicsSceneWidth.load(),graphicsSceneHeight.load(),
        static_cast<jint>(renderGameScale.load()*1000000),static_cast<jint>(renderAppliedScale.load()*1000000),static_cast<jint>(renderScaleCalls.load()),renderScaleStatus.load(),
        renderReadbackWidth.load(),renderReadbackHeight.load(),static_cast<jint>(renderReadbacks.load()),static_cast<jint>(renderReadbackErrors.load())};
    jintArray result=env->NewIntArray(12);env->SetIntArrayRegion(result,0,12,values);return result;
}

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureAvatarFade(JNIEnv*,jclass,jboolean active){avatarFadeEnabled=active;}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_avatarFadeState(JNIEnv* env,jclass){
    jint values[]={avatarFadeStatus.load(),avatarFadeEnabled?1:0,avatarFadeCount.load(),static_cast<jint>(avatarFadeCalls.load()),
        static_cast<jint>(avatarFadeOverrides.load()),static_cast<jint>(avatarFadeRestores.load()),avatarFadeRequested.load(),avatarFadeOutput.load()};
    jintArray result=env->NewIntArray(8);env->SetIntArrayRegion(result,0,8,values);return result;
}

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureAvatarSwitch(JNIEnv*,jclass,jboolean active){avatarSwitchEnabled=active;}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_avatarSwitchState(JNIEnv* env,jclass){
    jint values[]={avatarSwitchStatus.load(),avatarSwitchEnabled?1:0,static_cast<jint>(avatarSwitchCalls.load()),static_cast<jint>(avatarSwitchOverrides.load()),static_cast<jint>(avatarSwitchAccepted.load()),avatarSwitchLastFail.load(),static_cast<jint>(avatarSwitchMessages.load()),avatarSwitchMessageFail.load(),avatarSwitchMessageCaller.load(),static_cast<jint>(avatarSwitchRetCalls.load()),avatarSwitchRetCode.load(),avatarSwitchRetCaller.load(),static_cast<jint>(avatarSwitchRequests.load()),static_cast<jint>(avatarSwitchSent.load())};
    jintArray result=env->NewIntArray(14);env->SetIntArrayRegion(result,0,14,values);return result;
}

extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_avatarSwitchTraceState(JNIEnv* env,jclass){
    jint values[14]={avatarSwitchTraceMask.load(),avatarSwitchTraceReason.load()};
    values[12]=avatarSwitchToastCaller.load();values[13]=static_cast<jint>(avatarSwitchToasts.load());
    for(int i=0;i<10;i++)values[i+2]=static_cast<jint>(avatarSwitchExitCounts[i].load());
    jintArray result=env->NewIntArray(14);env->SetIntArrayRegion(result,0,14,values);return result;
}

extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureFov(JNIEnv*,jclass,jboolean active,jfloat value,jboolean preserveAim){
    fovEnabled=active;fovPreserveAim=preserveAim;
    if(std::isfinite(value)&&value>=15.f&&value<=170.f)fovValue=value;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_fovState(JNIEnv* env,jclass){
    jint values[]={fovStatus.load(),fovEnabled?1:0,static_cast<jint>(fovValue.load()*1000),fovPreserveAim?1:0,
        static_cast<jint>(fovSetterCalls.load()),static_cast<jint>(fovSetterOverrides.load()),
        static_cast<jint>(fovApplyCalls.load()),static_cast<jint>(fovApplyOverrides.load())};
    jintArray result=env->NewIntArray(8);env->SetIntArrayRegion(result,0,8,values);return result;
}
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureBurstAnimation(JNIEnv*,jclass,jboolean active){
    burstAnimationEnabled=active;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_burstAnimationState(JNIEnv* env,jclass){
    jint values[]={burstAnimationStatus.load(),burstAnimationEnabled?1:0,
        static_cast<jint>(burstAnimationCalls.load()),static_cast<jint>(burstAnimationSkipped.load())};
    jintArray result=env->NewIntArray(4);env->SetIntArrayRegion(result,0,4,values);return result;
}
extern "C" JNIEXPORT void JNICALL Java_com_qi_vovotool_NativeBridge_configureFog(JNIEnv*,jclass,jboolean active){
    fogDisabled=active;
}
extern "C" JNIEXPORT jintArray JNICALL Java_com_qi_vovotool_NativeBridge_fogState(JNIEnv* env,jclass){
    jint values[]={fogStatus.load(),fogDisabled?1:0,
        static_cast<jint>(fogCalls.load()),static_cast<jint>(fogCleared.load())};
    jintArray result=env->NewIntArray(4);env->SetIntArrayRegion(result,0,4,values);return result;
}
