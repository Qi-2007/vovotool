package com.qi.vovotool;

import android.content.SharedPreferences;
import java.util.LinkedHashMap;
import java.util.Map;

/** Each feature contributes its effective, persistent settings to the same snapshot. */
final class FeatureConfig {
    static final String[] COLUMNS = {"enabled", "capture", "mouse_scale", "touchpad_gain", "hide_uid",
            "focus_guard", "portable_craft", "craft_key", "craft_meta",
            "portable_daily", "daily_key", "daily_meta", "qr_login", "portable_expedition", "expedition_key",
            "expedition_meta", "graphics_enabled", "render_resolution", "render_width", "render_height",
            "target_fps", "system_fps_unlock", "effect_enhance", "veg_percent", "render_path",
            "skip_team_loading", "disable_character_fade",
            DeveloperMode.LEVEL_KEY, "pickup_mask", "pickup_list", "pickup_names",
            "skip_teleport_animation", "fov_enabled", "fov_value", "fov_preserve_aim", "disable_burst_anim",
            "disable_fog", DamageTextFeature.KEY, UnderwaterMaskFeature.KEY, CameraCollisionFeature.KEY,
            ClockSpeedupFeature.KEY, ClimbRecenterFeature.KEY};
    final SharedPreferences prefs;
    final String game;
    private final Map<String, Object> values = new LinkedHashMap<>();

    FeatureConfig(SharedPreferences prefs, String game) {
        this.prefs = prefs;
        this.game = game;
        put(DeveloperMode.LEVEL_KEY, Settings.developerLevel(prefs));
    }

    void put(String key, Object value) {
        if (values.containsKey(key))
            throw new IllegalArgumentException("Duplicate config key " + key);
        values.put(key, value instanceof Boolean ? ((Boolean) value ? 1 : 0) : value);
    }

    GameConfig snapshot() {
        for (String key : COLUMNS)
            if (!values.containsKey(key)) throw new IllegalStateException("Missing config key " + key);
        return new GameConfig(values, Settings.reporting(prefs), prefs.getBoolean(Settings.TOUCHPAD_COMPAT, false));
    }
}
