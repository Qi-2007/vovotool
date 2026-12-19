package com.qi.vovotool;

final class MapMouseFeature extends Feature {
    static final FeatureState MAP_MOUSE_STATE =
            new FeatureState("mapMouseState", 6, NativeBridge::mapMouseState);
    MapMouseFeature() {
        super(MAP_MOUSE_STATE);
    }
}
