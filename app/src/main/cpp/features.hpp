#pragma once

#include "feature_pins.hpp"
#include "uid_visibility.hpp"
#include "crafting.hpp"
#include "game_notice.hpp"
#include "map_resin.hpp"
#include "expedition.hpp"
#include "map_expedition.hpp"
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
#include "clock_speedup.hpp"
#include "avatar_fade.hpp"
#include "damage_text.hpp"
#include "underwater_mask.hpp"
#include "camera_collision.hpp"
#include "climb_recenter.hpp"
#include "auto_pickup.hpp"
#include "pc_input.hpp"
#include "focus_guard.hpp"
#include "touchpad.hpp"
#include "keyboard.hpp"
#include "pointer_capture.hpp"

#ifdef VOVOTOOL_INTERNAL
#include "internal.hpp"
#endif

void verifyFeatures(P address) {
    gameNotice::verified=pinsMatch(address,profile::active->gameNoticePins);
    craftVerified=pinsMatch(address,profile::active->craftPins);
    dailyVerified=pinsMatch(address,profile::active->dailyPins);
    expeditionVerified=pinsMatch(address,profile::active->expeditionPins);
    pickupStatus=pinsMatch(address,profile::active->pickupPins)?1:-1;
}

void installFeatures(P address) {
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
    damageText::install(address);
    underwaterMask::install(address);
    cameraCollision::install(address);
    climbRecenter::install(address);
    installTeamLoading(address);
    installHandbookDaily(address);
    mapResin::install(address);
    mapExpedition::install(address);
    teleport::installHooks(address);
    clockSpeedup::install(address);
#ifdef VOVOTOOL_INTERNAL
    internal::install(address);
#endif
}

void updateFrameFeatures(P b) {
    updateGraphics(b);
    updateAvatarFade(b);
}

void updateReadyFeatures(P b) {
    gameNotice::update(b);
    updateUidVisibility(b);
    updateCrafting(b);
    updateExpedition(b);
    updateDaily(b);
    updateHandbookClose(b);
    updatePickup(b);
    heartbeat();
#ifdef VOVOTOOL_INTERNAL
    internal::update(b);
#endif
}
