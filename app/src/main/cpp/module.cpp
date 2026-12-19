#include "lsposed_native.hpp"
#ifdef VOVOTOOL_INTERNAL
#include "internal_profile.hpp"
#else
#include "profile.hpp"
#endif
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
#include "features.hpp"
void tickHook(void* self,void* method){
    originalTick(self,method);ticks++;
    static thread_local bool entered=false;if(entered)return;
    entered=true;
    const P b=base.load();
    try {
        if (b) updateFrameFeatures(b);
        if(b&&ready(b)&&reinterpret_cast<P>(self)==manager){
            if(enabled){if(!applied||read<int>(manager+offsets().device)!=1||read<int>(input+offsets().inputMode)!=2)apply(b);}
            else if(applied)restore(b);
            else if(stage==1)stage=4;
            updateLookFactors();
            cursor=effectiveCursor(read<int>(manager+offsets().cursor,1000));inputMode=read<int>(input+offsets().inputMode,-1);
            updateReadyFeatures(b);
        }
    }catch(...){enabled=false;stage=-3;log("Native input call failed; module disabled for this process");}
    entered=false;
}
void install(P address){
    std::lock_guard<std::mutex> guard(installMutex);
    if(base||!hookFunction)return;
    base=address;stage=1;
    const bool corePins=pinsMatch(address,profile::active->corePins);
    verifyFeatures(address);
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
    installFeatures(address);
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
#include "jni/exports.hpp"
