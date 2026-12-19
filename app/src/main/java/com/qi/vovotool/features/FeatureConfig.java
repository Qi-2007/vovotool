package com.qi.vovotool;

import android.content.SharedPreferences;
import android.database.MatrixCursor;
import java.util.LinkedHashMap;
import java.util.Map;

/** Build one row per request. Existing clients may still read the original columns by index. */
final class FeatureConfig {
    private static final String[] LEGACY = {"enabled", "capture", "mouse_scale", "touchpad_gain", "proxy_port",
            "proxy_token", "hide_uid", "focus_guard", "portable_craft", "craft_key", "craft_meta",
            "portable_daily", "daily_key", "daily_meta", "qr_login", "portable_expedition", "expedition_key",
            "expedition_meta", "graphics_enabled", "render_resolution", "render_width", "render_height",
            "target_fps", "system_fps_unlock", "effect_enhance", "veg_percent", "render_path", "render_capture",
            "look_refresh", "skip_team_loading", "disable_character_fade", "no_avatar_switch_cd",
            "developer_level", "region_unlock_token", "pickup_mask", "pickup_list", "pickup_names",
            "skip_teleport_animation", "fov_enabled", "fov_value", "fov_preserve_aim", "disable_burst_anim",
            "disable_fog"};
    final SharedPreferences prefs;
    final String game;
    final boolean selected;
    private final Map<String, Object> values = new LinkedHashMap<>();

    FeatureConfig(SharedPreferences prefs, String game, boolean selected) {
        this.prefs = prefs;
        this.game = game;
        this.selected = selected;
    }

    void put(String key, Object value) {
        if (values.containsKey(key))
            throw new IllegalArgumentException("Duplicate config key " + key);
        values.put(key, value instanceof Boolean ? ((Boolean) value ? 1 : 0) : value);
    }

    MatrixCursor cursor() {
        Map<String, Object> ordered = new LinkedHashMap<>();
        for (String key : LEGACY) {
            if (!values.containsKey(key))
                throw new IllegalStateException("Missing config key " + key);
            ordered.put(key, values.get(key));
        }
        ordered.putAll(values);
        MatrixCursor row = new MatrixCursor(ordered.keySet().toArray(new String[0]), 1);
        row.addRow(ordered.values().toArray());
        return row;
    }
}
