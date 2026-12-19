package com.qi.vovotool;

final class UnderwaterMaskFeature extends GraphicsToggleFeature {
    static final String KEY = "disable_underwater_mask";
    static final FeatureState UNDERWATER_MASK_STATE =
            new FeatureState("underwaterMaskState", 2, NativeBridge::underwaterMaskState);

    UnderwaterMaskFeature() {
        super(KEY, "禁用水下遮罩", "水下遮罩保持原样", UNDERWATER_MASK_STATE);
    }

    @Override
    void configure(boolean enabled) {
        NativeBridge.configureUnderwaterMask(enabled);
    }
}
