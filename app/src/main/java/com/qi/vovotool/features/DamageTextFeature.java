package com.qi.vovotool;

final class DamageTextFeature extends GraphicsToggleFeature {
    static final String KEY = "hide_damage_text";
    static final FeatureState DAMAGE_TEXT_STATE =
            new FeatureState("damageTextState", 2, NativeBridge::damageTextState);

    DamageTextFeature() {
        super(KEY, "隐藏伤害跳字", "伤害跳字保持原样", DAMAGE_TEXT_STATE);
    }

    @Override
    void configure(boolean enabled) {
        NativeBridge.configureDamageText(enabled);
    }
}
