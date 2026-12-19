package com.qi.vovotool;

final class TouchLookFeature extends Feature {
    static final FeatureState TOUCH_LOOK_STATE =
            new FeatureState("touchLookState", 3, NativeBridge::touchLookState);
    TouchLookFeature() {
        super(TOUCH_LOOK_STATE);
    }
}
