// Exercise production installation against a sparse, non-executable fake library.
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <sys/mman.h>
#include "module.cpp"

static P image,failAt;
static bool tickInstalled;
static int fakeHook(void* where,void*,void**){
    if((P)where==failAt)return -1;
    if((P)where==image+profile::active->tick)tickInstalled=true;
    return 0;
}
template<size_t N> void seed(const profile::Pin (&pins)[N]){
    for(const auto& pin:pins)std::memcpy((void*)(image+pin.rva),pin.bytes,sizeof(pin.bytes));
}
void simulate(P mismatch,P failure=0){
    base=0;tickInstalled=false;failAt=image+failure;menuTapProbe={};
    if(mismatch)*(unsigned char*)(image+mismatch)^=1;
    install(image);
    if(mismatch)*(unsigned char*)(image+mismatch)^=1;
}
void exercise(const profile::Profile& config){
    profile::active=&config;
    const size_t size=std::max({config.singletonRoot,config.underwaterMaskFlag,config.highQualityHalfParticle})+0x1000;
    image=(P)mmap(nullptr,size,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    assert(image!=(P)MAP_FAILED);
    hookFunction=fakeHook;
    seed(profile::active->corePins);seed(profile::active->craftPins);seed(profile::active->expeditionPins);seed(profile::active->dailyPins);
    seed(profile::active->mapMousePins);seed(profile::active->menuMousePins);seed(profile::active->menuTapPins);seed(profile::active->uidPins);
    seed(config.gameNoticePins);
    seed(config.particleResolutionPins);
    for(const auto& pin:config.particleResolutionPins){
        particleResolution::install(image);
        assert(particleResolution::ready);
        *(unsigned char*)(image+pin.rva)^=1;
        particleResolution::install(image);
        assert(!particleResolution::ready);
        *(unsigned char*)(image+pin.rva)^=1;
    }
    failAt=image+config.graphicsLayerDisable;
    particleResolution::install(image);
    assert(!particleResolution::ready);
    failAt=image+config.graphicsPreCull;
    particleResolution::install(image);
    assert(!particleResolution::ready);
    failAt=0;
    write<uint8_t>(image+config.highQualityHalfParticle,2);
    particleResolution::install(image);
    assert(!particleResolution::ready);
    write<uint8_t>(image+config.highQualityHalfParticle,0);
    seed(config.pickupPins);
    seed(config.teleportPins);
    seed(config.clockSpeedupPins);
    seed(config.fovZoomPins);
    seed(config.fovPins);seed(config.eventCameraPins);seed(config.fogPins);
    seed(config.damageTextPins);
    seed(config.underwaterMaskPins);
    seed(config.cameraCollisionPins);
    seed(config.climbCameraPins);
    seed(config.climbRecenterPins);
    simulate(0);
    assert(tickInstalled&&fovStatus==1&&burstAnimationStatus==1&&fogStatus==1&&damageText::status==1);
    assert(underwaterMask::status==1&&cameraCollision::status==1);
    assert(gameNotice::verified);
    for(const auto& pin:config.gameNoticePins){
        simulate(pin.rva);
        assert(!gameNotice::verified&&dailyVerified&&tickInstalled);
    }
    assert(fovZoom::ready);
    for(const auto& pin:config.fovZoomPins){
        simulate(pin.rva);
        assert(!fovZoom::ready&&fovStatus==1&&tickInstalled);
    }
    assert(climbRecenter::status==1);
    for(const auto& pin:config.climbRecenterPins){
        simulate(pin.rva);
        assert(climbRecenter::status==-1&&cameraCollision::status==1&&cameraCollision::climbReady&&tickInstalled);
    }
    simulate(0,config.climbFollowTick);
    assert(climbRecenter::status==-2&&cameraCollision::status==1&&tickInstalled);
    assert(cameraCollision::climbReady);
    for(const auto& pin:config.climbCameraPins){
        simulate(pin.rva);
        assert(cameraCollision::status==1&&!cameraCollision::climbReady&&climbRecenter::status==-1&&tickInstalled);
    }
    for(const auto& pin:config.cameraCollisionPins){
        simulate(pin.rva);
        assert(cameraCollision::status==-1&&tickInstalled&&underwaterMask::status==1&&fovStatus==1);
    }
    simulate(0,config.cameraCollisionTick);
    assert(cameraCollision::status==-2&&tickInstalled&&underwaterMask::status==1&&fovStatus==1);
    for(const auto& pin:config.underwaterMaskPins){
        simulate(pin.rva);
        assert(underwaterMask::status==-1&&tickInstalled&&damageText::status==1&&cameraCollision::status==1);
    }
    write<uint8_t>(image+config.underwaterMaskFlag,2);
    simulate(0);
    assert(underwaterMask::status==-1&&tickInstalled);
    write<uint8_t>(image+config.underwaterMaskFlag,1);
    simulate(0,config.underwaterLateTick);
    assert(underwaterMask::status==-2&&tickInstalled&&damageText::status==1);
    for(const auto& pin:config.damageTextPins){
        simulate(pin.rva);
        assert(damageText::status==-1&&tickInstalled&&fogStatus==1&&underwaterMask::status==1);
    }
    simulate(0,config.showOneDamageText);
    assert(damageText::status==-2&&tickInstalled&&fogStatus==1);
    for(P rva:{config.fovSetter,config.fovApply}){
        simulate(rva);
        assert(tickInstalled&&fovStatus==-1&&burstAnimationStatus==1&&fogStatus==1);
    }
    simulate(config.eventCameraHandler);
    assert(tickInstalled&&fovStatus==1&&burstAnimationStatus==-1&&fogStatus==1);
    for(P rva:{config.fogUpdate,config.fogUpload}){
        simulate(rva);
        assert(tickInstalled&&fovStatus==1&&burstAnimationStatus==1&&fogStatus==-1);
    }
    seed(config.mapResinPins);
    seed(config.mapExpeditionPins);
    seed(config.handbookDailyPins);
    seed(config.handbookClosePins);
    simulate(0);
    assert(handbookDailyReady&&handbookCloseVerified&&dailyVerified&&tickInstalled&&mapResin::ready);
    assert(mapExpedition::ready&&expeditionVerified);
    for(const auto& pin:config.mapExpeditionPins){
        simulate(pin.rva);
        assert(!mapExpedition::ready&&expeditionVerified&&mapResin::ready&&tickInstalled);
    }
    simulate(0,config.mapRewardClick);
    assert(!mapExpedition::ready&&expeditionVerified&&mapResin::ready&&tickInstalled);
    for(const auto& pin:config.mapResinPins){
        simulate(pin.rva);
        assert(!mapResin::ready&&craftVerified&&handbookDailyReady&&tickInstalled);
    }
    simulate(0,config.mapResinClick);
    assert(!mapResin::ready&&craftVerified&&menuTapProbe.pickUi&&tickInstalled);
    simulate(config.openPageByName);
    assert(!mapResin::ready&&!craftVerified&&handbookDailyReady&&tickInstalled);
    for(const auto& pin:config.handbookClosePins){
        simulate(pin.rva);
        assert(!handbookCloseVerified&&handbookDailyReady&&dailyVerified&&tickInstalled);
    }
    for(const auto& pin:config.handbookDailyPins){
        simulate(pin.rva);
        assert(!handbookDailyReady&&dailyVerified&&tickInstalled);
    }
    simulate(0,config.handbookGotoGuild);
    assert(!handbookDailyReady&&dailyVerified&&tickInstalled);
    simulate(0);
    assert(teleport::status==1&&clockSpeedup::status==1&&tickInstalled);
    for(const auto& pin:config.clockSpeedupPins){
        simulate(pin.rva);
        assert(clockSpeedup::status==-1&&teleport::status==1&&tickInstalled);
    }
    simulate(0,config.clockTargetTick);
    assert(clockSpeedup::status==-2&&teleport::status==1&&tickInstalled);
    for(const auto& pin:config.teleportPins){
        simulate(pin.rva);
        assert(teleport::status==-1&&tickInstalled&&pickupStatus==1&&clockSpeedup::status==1);
    }
    for(P rva:{config.transmitOnEvent,config.transmitBlackScreen,config.transmitByServer}){
        simulate(0,rva);
        assert(teleport::status==-2&&tickInstalled&&pickupStatus==1);
    }
    simulate(0);
    assert(pickupStatus==1);
    simulate(config.pickupPress);
    assert(pickupStatus==-1&&tickInstalled);
    simulate(0);
    assert(tickInstalled&&stage==1&&craftVerified&&dailyVerified&&expeditionVerified&&menuTapProbe.pickUi);
    for(P rva:{profile::active->transformParent,profile::active->componentGameObject}){
        simulate(rva);
        assert(tickInstalled&&menuDragReady&&!menuTapProbe.pickUi&&uidStatus==-1);
    }
    simulate(profile::active->uidTextSetter);
    assert(tickInstalled&&menuTapProbe.pickUi&&uidStatus==-1);
    simulate(profile::active->stringFromUtf16);
    assert(tickInstalled&&!craftVerified&&!mapResin::ready&&dailyVerified&&expeditionVerified&&uidStatus==-1);
    simulate(profile::active->dailyRewardTaken);
    assert(tickInstalled&&craftVerified&&!dailyVerified&&!handbookDailyReady&&expeditionVerified);
    simulate(profile::active->openExpedition);
    assert(tickInstalled&&craftVerified&&dailyVerified&&!expeditionVerified&&!mapExpedition::ready);
    enabled=true;windowFocused=true;stage=2;expeditionEnabled=true;
    assert(!Java_com_qi_vovotool_NativeBridge_expeditionKey(nullptr,nullptr,true));
    assert(!expeditionPending);
    simulate(profile::active->tick);
    assert(!tickInstalled&&stage==-1&&damageText::status==1&&underwaterMask::status==1);
    for(P rva:{profile::active->tick,profile::active->keyboardUpdate}){
        simulate(0,rva);
        assert(!tickInstalled&&stage==-2);
    }
    munmap((void*)image,size);
    puts("PASS: shared dependencies, isolated optional failures and core failure reporting");
}

int main(){
    assert(!profile::forPackage("com.miHoYo.GenshinImpact:service"));
    assert(!profile::forPackage("com.miHoYo.YuanshenX"));
    assert(profile::forPackage("com.miHoYo.Yuanshen")==&profile::cn);
    assert(profile::forPackage("com.miHoYo.GenshinImpact")==&profile::global);
    exercise(profile::cn);
    exercise(profile::global);
}
