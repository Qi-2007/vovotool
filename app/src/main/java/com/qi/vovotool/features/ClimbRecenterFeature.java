package com.qi.vovotool;

final class ClimbRecenterFeature extends GraphicsToggleFeature {
    static final String KEY = "disable_climb_recenter";
    static final FeatureState CLIMB_RECENTER_STATE =
            new FeatureState("climbRecenterState", 2, NativeBridge::climbRecenterState);

    ClimbRecenterFeature() {
        super(KEY, "禁用攀爬镜头回正", "攀爬镜头回正保持原样", CLIMB_RECENTER_STATE);
    }

    @Override
    void configure(boolean enabled) {
        NativeBridge.configureClimbRecenter(enabled);
    }
}
