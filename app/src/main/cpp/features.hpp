#pragma once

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
#include "pc_input.hpp"
#include "focus_guard.hpp"
#include "touchpad.hpp"
#include "keyboard.hpp"
#include "pointer_capture.hpp"

#ifdef VOVOTOOL_INTERNAL
#include "internal.hpp"
#endif

void verifyFeatures(P address) {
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
    installTeamLoading(address);
    installHandbookDaily(address);
    teleport::installHooks(address);
    installAvatarSwitch(address);
    installRegionUnlock(address);
#ifdef VOVOTOOL_INTERNAL
    internal::install(address);
#endif
}

void updateFrameFeatures(P b) {
    updateGraphics(b);
    updateAvatarFade(b);
}

void updateReadyFeatures(P b) {
    updateUidVisibility(b);
    updateCrafting(b);
    updateExpedition(b);
    updateDaily(b);
    updateHandbookClose(b);
    updateRegionUnlock(b);
    updatePickup(b);
    heartbeat();
#ifdef VOVOTOOL_INTERNAL
    internal::update(b);
#endif
}
