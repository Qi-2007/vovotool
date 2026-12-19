package com.qi.vovotool;

import android.content.SharedPreferences;
import android.database.MatrixCursor;
import android.os.Bundle;
import java.lang.reflect.Proxy;
import java.util.Arrays;
import java.util.HashMap;
import java.util.Map;

/** Run under app_process with real Android cursors and bundles, without installing the APK. */
public final class FeatureRegistryTest {
    private static final String COLUMNS = "enabled capture mouse_scale touchpad_gain proxy_port proxy_token "
            + "hide_uid focus_guard portable_craft craft_key craft_meta portable_daily daily_key daily_meta "
            + "qr_login portable_expedition expedition_key expedition_meta graphics_enabled render_resolution "
            + "render_width render_height target_fps system_fps_unlock effect_enhance veg_percent render_path "
            + "render_capture look_refresh skip_team_loading disable_character_fade no_avatar_switch_cd "
            + "developer_level region_unlock_token pickup_mask pickup_list pickup_names skip_teleport_animation "
            + "fov_enabled fov_value fov_preserve_aim disable_burst_anim disable_fog";

    private static void check(boolean ok, String label) {
        if (!ok) throw new AssertionError(label);
    }

    public static void main(String[] args) {
        Map<String,Object> values = new HashMap<>();
        SharedPreferences prefs = (SharedPreferences) Proxy.newProxyInstance(
                FeatureRegistryTest.class.getClassLoader(), new Class<?>[]{SharedPreferences.class},
                (proxy, method, params) -> values.getOrDefault(params[0], params[1]));
        FeatureRegistry registry = new FeatureRegistry();
        try (MatrixCursor c = registry.config(prefs, Settings.GAME, true)) {
            check(c.moveToFirst() && c.getCount() == 1, "one configuration row");
            String[] legacy = COLUMNS.split(" ");
            check(Arrays.equals(legacy, Arrays.copyOf(c.getColumnNames(), legacy.length)), "legacy column order");
            check(Feature.flag(c,"enabled") && Feature.flag(c,"capture"), "input defaults");
            check(!Feature.flag(c,"portable_daily") && !Feature.flag(c,"hide_uid"), "level gates");
            check(c.getFloat(39) == 90f && c.getInt(25) == 100 && c.getInt(26) == 3, "graphics defaults");
            check(c.getFloat(2) == 0.02f && c.getFloat(3) == 0.25f, "sensitivity defaults");
        }
        values.put("developer_level", 1);
        values.put("fov_value", 106.5f);
        values.put("daily_key", 42);
        values.put("disable_fog", true);
        registry.localCall(null, "capture_render", null, null);
        try (MatrixCursor cn = registry.config(prefs, Settings.GAME, true);
             MatrixCursor global = registry.config(prefs, Settings.GAME_OS, false)) {
            check(cn.moveToFirst() && global.moveToFirst(), "both profiles");
            check(Feature.flag(cn,"qr_login") && !Feature.flag(global,"qr_login"), "CN-only login");
            check(Feature.flag(cn,"portable_daily") && cn.getInt(12) == 42, "shortcut");
            check(cn.getFloat(39) == 106.5f && Feature.flag(cn,"disable_fog"), "visual settings");
            check(cn.getLong(27) > 0 && global.getLong(27) == 0, "selected game only");
        }
        Bundle report = new Bundle();
        report.putIntArray("state", new int[]{2});
        report.putIntArray("fovState", new int[8]);
        report.putIntArray("systemFpsState", new int[4]);
        registry.accept(report);
        report.putIntArray("fovState", new int[3]);
        registry.accept(report);
        Bundle diag = new Bundle();
        registry.diagnostics(diag);
        check(diag.getIntArray("state").length == 1, "legacy short state");
        check(diag.getIntArray("fovState").length == 8, "reject malformed state");
        check(!diag.containsKey("systemFpsState"), "system-only field");
        registry.clear();
        check(FovFeature.FOV_STATE.get().length == 0, "clear on region change");
        registry.register(new Feature() {
            @Override void write(FeatureConfig row) { row.put("test_key", 7); }
        });
        try (MatrixCursor c = registry.config(prefs, Settings.GAME, true)) {
            check(c.moveToFirst() && c.getInt(c.getColumnIndexOrThrow("test_key")) == 7 && c.getLong(27) == 0, "extension and reset");
        }
        try {
            registry.register(new FovFeature());
            throw new AssertionError("duplicate field accepted");
        } catch (IllegalArgumentException expected) {
            check(expected.getMessage().contains("fovState"), "duplicate state diagnostic");
        }
        System.out.println("PASS: config layout, defaults, region gates, reports, reset, extension");
    }
}
