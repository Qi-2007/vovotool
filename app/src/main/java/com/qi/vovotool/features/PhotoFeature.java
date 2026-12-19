package com.qi.vovotool;

final class PhotoFeature extends Feature {
    static final FeatureState PHOTO_STATE = new FeatureState("photoState", 10, NativeBridge::photoState);
    PhotoFeature() {
        super(PHOTO_STATE);
    }
}
