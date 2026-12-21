package com.qi.vovotool;

import android.content.SharedPreferences;
import android.database.MatrixCursor;
import android.os.Binder;
import android.os.Bundle;
import android.os.RemoteException;
import io.github.libxposed.service.IXposedService;
import io.github.libxposed.service.XposedProvider;
import io.github.libxposed.service.XposedService;
import io.github.libxposed.service.XposedServiceHelper;
import java.lang.reflect.Proxy;
import java.util.HashMap;
import java.util.Map;
import org.json.JSONException;
import org.json.JSONObject;

/** Run under app_process with real Android cursors and bundles, without installing the APK. */
public final class FeatureRegistryTest {
    private static final String COLUMNS = "enabled capture mouse_scale touchpad_gain proxy_port proxy_token "
            + "hide_uid focus_guard portable_craft craft_key craft_meta portable_daily daily_key daily_meta "
            + "qr_login portable_expedition expedition_key expedition_meta graphics_enabled render_resolution "
            + "render_width render_height target_fps system_fps_unlock effect_enhance veg_percent render_path "
            + "render_capture look_refresh skip_team_loading disable_character_fade "
            + "developer_level pickup_mask pickup_list pickup_names skip_teleport_animation "
            + "fov_enabled fov_value fov_preserve_aim disable_burst_anim disable_fog hide_damage_text "
            + "disable_underwater_mask disable_camera_collision clock_speedup disable_climb_recenter";

    private static void check(boolean ok, String label) {
        if (!ok) throw new AssertionError(label);
    }

    static final class Prefs {
        final Map<String, Object> values = new HashMap<>();
        SharedPreferences.OnSharedPreferenceChangeListener listener;
        final SharedPreferences prefs = (SharedPreferences) Proxy.newProxyInstance(
                FeatureRegistryTest.class.getClassLoader(), new Class<?>[]{SharedPreferences.class},
                (proxy, method, params) -> {
                    switch (method.getName()) {
                        case "getAll": return new HashMap<>(values);
                        case "registerOnSharedPreferenceChangeListener":
                            listener = (SharedPreferences.OnSharedPreferenceChangeListener) params[0];
                            return null;
                        case "getBoolean": case "getInt": case "getLong": case "getFloat": case "getString":
                            return values.getOrDefault(params[0], params[1]);
                        default: throw new AssertionError(method);
                    }
                });

        void publish(String key, String raw) {
            if (key == null) values.clear();
            else values.put(key, raw);
            check(listener != null, "remote listener registered");
            listener.onSharedPreferenceChanged(prefs, key);
        }
    }

    private static void defaults(FeatureRegistry registry, boolean internal) {
        GameConfig config = registry.config(new Prefs().prefs, Settings.GAME);
        check(!config.needsBackend(), "default configuration requires no backend");
        try (MatrixCursor c = config.cursor(Bundle.EMPTY)) {
            check(c.moveToFirst() && c.getCount() == 1, "one configuration row");
            for (String key : COLUMNS.split(" ")) check(c.getColumnIndex(key) >= 0, "missing " + key);
            if (!internal) check(c.getColumnCount() == COLUMNS.split(" ").length, "unexpected public configuration field");
            check(Feature.flag(c,"enabled") && Feature.flag(c,"capture"), "input defaults");
            check(!Feature.flag(c, "hide_damage_text"), "damage text visible by default");
            check(!Feature.flag(c, "disable_underwater_mask"), "underwater mask visible by default");
            check(!Feature.flag(c, "disable_climb_recenter"), "climb recenter enabled by default");
            check(!Feature.flag(c, "disable_camera_collision"), "camera collision enabled by default");
            check(!Feature.flag(c,"portable_daily") && !Feature.flag(c,"hide_uid"), "level gates");
            check(c.getFloat(c.getColumnIndexOrThrow("fov_value")) == 90f
                    && c.getInt(c.getColumnIndexOrThrow("veg_percent")) == 100
                    && c.getInt(c.getColumnIndexOrThrow("render_path")) == 3, "graphics defaults");
            check(c.getFloat(c.getColumnIndexOrThrow("mouse_scale")) == 0.02f
                    && c.getFloat(c.getColumnIndexOrThrow("touchpad_gain")) == 0.25f, "sensitivity defaults");
        }
    }

    private static void backendSwitches(FeatureRegistry registry) throws JSONException {
        Prefs local = new Prefs();
        local.values.put("hide_damage_text", true);
        local.values.put("disable_underwater_mask", true);
        local.values.put("disable_camera_collision", true);
        local.values.put("clock_speedup", true);
        Bundle runtime = new Bundle();
        runtime.putInt("proxy_port", 12345);
        runtime.putString("proxy_token", "test-endpoint");
        runtime.putLong("look_refresh", 18L);
        runtime.putLong("render_capture", 19L);
        for (int level = 0; level <= 2; level++) {
            local.values.put(DeveloperMode.LEVEL_KEY, level);
            for (int flags = 0; flags < 4; flags++) {
                boolean requested = (flags & 1) != 0;
                boolean touchpad = (flags & 2) != 0;
                local.values.put(Settings.REPORT_ENABLED, requested);
                local.values.put(Settings.TOUCHPAD_COMPAT, touchpad);
                boolean reporting = Settings.reporting(local.prefs);
                String label = "level " + level + ", flags " + flags;
                check(reporting == (level == 2 && requested), "developer gate " + label);
                String raw = registry.config(local.prefs, Settings.GAME).encode();
                JSONObject stored = new JSONObject(raw).getJSONObject("values");
                for (String key : runtime.keySet()) check(!stored.has(key), "persisted runtime field " + key);
                GameConfig config = GameConfig.decode(raw);
                check(config.flag("hide_damage_text") && config.flag("disable_underwater_mask")
                        && config.flag("disable_camera_collision"),
                        "graphics toggles independent of backend and level " + label);
                check(config.flag("portable_daily") == (level >= 1) && config.flag("qr_login") == (level >= 1),
                        "effective shortcut and login flags " + label);
                check(config.flag("clock_speedup") == (level >= 1) && !config.flag("skip_teleport_animation"),
                        "clock speedup level gate independent of teleport " + label);
                check(config.reporting == reporting && config.touchpad == touchpad
                        && config.needsBackend() == (reporting || touchpad), "backend gate " + label);
                int[] calls = {0};
                config.exchange((arg, data) -> {
                    calls[0]++;
                    check(touchpad ? Settings.TOUCHPAD_COMPAT.equals(arg) : arg == null, "proxy request " + label);
                    check(data == (reporting ? runtime : null), "report payload " + label);
                    return Bundle.EMPTY;
                }, runtime);
                check(calls[0] == (reporting || touchpad ? 1 : 0), "provider calls " + label);
                try (MatrixCursor c = config.cursor(runtime)) {
                    check(c.moveToFirst(), "runtime row");
                    check(c.getInt(c.getColumnIndexOrThrow("proxy_port")) == (touchpad ? 12345 : 0)
                            && c.getString(c.getColumnIndexOrThrow("proxy_token")).equals(touchpad ? "test-endpoint" : ""),
                            "touchpad gate " + label);
                    for (String key : new String[]{"look_refresh", "render_capture"}) {
                        check(c.getLong(c.getColumnIndexOrThrow(key)) == (reporting ? runtime.getLong(key) : 0L),
                                key + " gate " + label);
                    }
                }
            }
        }
    }

    /** Exercise the packaged provider, binder handoff and editor, with only the framework daemon simulated. */
    private static void serviceSync(FeatureRegistry registry) throws JSONException {
        Binder binder = new Binder();
        Map<String, String> saved = new HashMap<>();
        int[] writes = {0};
        IXposedService daemon = (IXposedService) Proxy.newProxyInstance(
                FeatureRegistryTest.class.getClassLoader(), new Class<?>[]{IXposedService.class}, (p, method, args) -> {
                    switch (method.getName()) {
                        case "asBinder": return binder;
                        case "requestRemotePreferences": return new Bundle();
                        case "updateRemotePreferences":
                            if (++writes[0] == 1) throw new RemoteException("simulated write failure");
                            Map<?, ?> put = (Map<?, ?>) ((Bundle) args[1]).getSerializable("put");
                            saved.put((String) args[0], (String) put.get(GameConfig.KEY));
                            return null;
                        default: throw new AssertionError(method);
                    }
                });
        binder.attachInterface(daemon, IXposedService.DESCRIPTOR);
        Bundle extras = new Bundle();
        extras.putBinder("binder", binder);
        new XposedProvider().call(IXposedService.SEND_BINDER, null, extras);
        XposedService[] bound = new XposedService[1];
        XposedServiceHelper.registerListener(new XposedServiceHelper.OnServiceListener() {
            public void onServiceBind(XposedService service) { bound[0] = service; }
            public void onServiceDied(XposedService service) { bound[0] = null; }
        });
        check(bound[0] != null, "provider delivers binder before app startup");
        Prefs local = new Prefs();
        GameConfig cn = registry.config(local.prefs, Settings.GAME);
        check(!VovoApplication.write(bound[0], Settings.GAME, cn, false) && saved.isEmpty(), "failed commit");
        check(VovoApplication.write(bound[0], Settings.GAME, cn, true)
                && cn.encode().equals(saved.get("settings_cn")), "retry bypasses failed write cache");
        check(VovoApplication.write(bound[0], Settings.GAME, cn, false) && writes[0] == 2, "unchanged snapshot skipped");
        local.values.put(Settings.TOUCHPAD_COMPAT, true);
        GameConfig os = registry.config(local.prefs, Settings.GAME_OS);
        check(VovoApplication.write(bound[0], Settings.GAME_OS, os, false)
                && GameConfig.decode(saved.get("settings_os")).touchpad
                && !GameConfig.decode(saved.get("settings_cn")).touchpad, "separate service groups");
    }

    private static void remoteUpdates(FeatureRegistry registry) throws JSONException {
        Prefs local = new Prefs();
        local.values.put(DeveloperMode.LEVEL_KEY, 2);
        local.values.put(Settings.REPORT_ENABLED, true);
        local.values.put("disable_underwater_mask", true);
        String reporting = registry.config(local.prefs, Settings.GAME).encode();
        local.values.put(Settings.REPORT_ENABLED, false);
        local.values.put(Settings.TOUCHPAD_COMPAT, true);
        local.values.put("disable_underwater_mask", false);
        local.values.put("hide_damage_text", true);
        String touchpad = registry.config(local.prefs, Settings.GAME_OS).encode();
        String disabled = registry.config(new Prefs().prefs, Settings.GAME_OS).encode();

        Prefs cn = new Prefs(), os = new Prefs();
        cn.values.put(GameConfig.KEY, reporting);
        Map<String, SharedPreferences> groups = new HashMap<>();
        groups.put("settings_cn", cn.prefs);
        groups.put("settings_os", os.prefs);
        RemoteSettings.bind(Settings.GAME, groups::get);
        RemoteSettings.bind(Settings.GAME_OS, groups::get);
        int[] changes = new int[2];
        RemoteSettings.listen(Settings.GAME, () -> changes[0]++);
        RemoteSettings.listen(Settings.GAME_OS, () -> changes[1]++);
        GameConfig initial = RemoteSettings.get(Settings.GAME);
        check(initial != null && initial.reporting && initial.flag("qr_login")
                && RemoteSettings.get(Settings.GAME_OS) == null, "initial snapshots");
        cn.publish("unrelated", "ignored");
        os.publish(GameConfig.KEY, touchpad);
        GameConfig global = RemoteSettings.get(Settings.GAME_OS);
        check(changes[0] == 0 && changes[1] == 1 && RemoteSettings.get(Settings.GAME) == initial
                && global != null && global.touchpad && !global.reporting && !global.flag("qr_login"),
                "OS update isolated from CN");
        check(global.flag("hide_damage_text") && !initial.flag("hide_damage_text"), "damage text per region");
        check(!global.flag("disable_underwater_mask") && initial.flag("disable_underwater_mask"),
                "underwater mask independent of damage text and region");

        Prefs camera = new Prefs();
        camera.values.put("disable_camera_collision", true);
        cn.publish(GameConfig.KEY, registry.config(camera.prefs, Settings.GAME).encode());
        GameConfig collision = RemoteSettings.get(Settings.GAME);
        check(changes[0] == 1 && collision.flag("disable_camera_collision")
                && !global.flag("disable_camera_collision") && !collision.flag("disable_underwater_mask")
                && !collision.flag("hide_damage_text") && !collision.needsBackend(),
                "live camera collision switch isolated from OS and underwater mask");
        camera.values.put("disable_camera_collision", false);
        cn.publish(GameConfig.KEY, registry.config(camera.prefs, Settings.GAME).encode());
        check(changes[0] == 2 && !RemoteSettings.get(Settings.GAME).flag("disable_camera_collision"),
                "live camera collision switch off");

        camera.values.put("disable_climb_recenter", true);
        cn.publish(GameConfig.KEY, registry.config(camera.prefs, Settings.GAME).encode());
        GameConfig climb = RemoteSettings.get(Settings.GAME);
        check(climb.flag("disable_climb_recenter") && !climb.flag("disable_camera_collision")
                && !global.flag("disable_climb_recenter") && !climb.needsBackend(), "independent climb recenter");
        camera.values.put("disable_climb_recenter", false);
        cn.publish(GameConfig.KEY, registry.config(camera.prefs, Settings.GAME).encode());
        check(!RemoteSettings.get(Settings.GAME).flag("disable_climb_recenter"), "restore climb recenter");

        Prefs clock = new Prefs();
        clock.values.put(DeveloperMode.LEVEL_KEY, 1);
        clock.values.put("skip_teleport_animation", true);
        check(!registry.config(clock.prefs, Settings.GAME).flag("clock_speedup"),
                "clock speedup off by default with teleport enabled");
        clock.values.put("clock_speedup", true);
        cn.publish(GameConfig.KEY, registry.config(clock.prefs, Settings.GAME).encode());
        GameConfig fast = RemoteSettings.get(Settings.GAME);
        check(fast.flag("clock_speedup") && !fast.needsBackend() && !global.flag("clock_speedup"),
                "clock speedup live update isolated from OS");
        clock.values.put("clock_speedup", false);
        cn.publish(GameConfig.KEY, registry.config(clock.prefs, Settings.GAME).encode());
        check(!RemoteSettings.get(Settings.GAME).flag("clock_speedup"), "clock speedup live switch off");

        JSONObject legacy = new JSONObject(reporting);
        legacy.getJSONObject("values").remove("disable_climb_recenter");
        check(!GameConfig.decode(legacy.toString()).flag("disable_climb_recenter"), "old snapshot defaults");
        legacy.getJSONObject("values").remove("clock_speedup");
        check(!GameConfig.decode(legacy.toString()).flag("clock_speedup"),
                "0.1.46 snapshot keeps normal clock speed");
        legacy.getJSONObject("values").remove("disable_camera_collision");
        GameConfig old = GameConfig.decode(legacy.toString());
        check(!old.flag("disable_camera_collision") && old.flag("disable_underwater_mask"),
                "0.1.45 snapshot keeps underwater mask preference and normal camera collision");
        legacy.getJSONObject("values").remove("disable_underwater_mask");
        legacy.getJSONObject("values").put("hide_damage_text", 1);
        cn.publish(GameConfig.KEY, legacy.toString());
        GameConfig previous = RemoteSettings.get(Settings.GAME);
        check(previous != null && !previous.flag("disable_underwater_mask") && previous.flag("hide_damage_text"),
                "0.1.44 snapshot preserves damage text preference and restores underwater mask");
        legacy.getJSONObject("values").remove("hide_damage_text");
        cn.publish(GameConfig.KEY, legacy.toString());
        GameConfig upgraded = RemoteSettings.get(Settings.GAME);
        check(upgraded != null && upgraded.reporting && !upgraded.flag("hide_damage_text")
                && !upgraded.flag("disable_underwater_mask"), "legacy snapshot keeps both effects");

        JSONObject partial = new JSONObject(reporting);
        partial.getJSONObject("values").remove("fov_value");
        JSONObject wrongType = new JSONObject(reporting);
        wrongType.getJSONObject("values").put("enabled", "invalid");
        JSONObject badDamage = new JSONObject(reporting);
        badDamage.getJSONObject("values").put("hide_damage_text", "true");
        JSONObject badMask = new JSONObject(reporting);
        badMask.getJSONObject("values").put("disable_underwater_mask", "true");
        JSONObject badCamera = new JSONObject(reporting);
        badCamera.getJSONObject("values").put("disable_camera_collision", "true");
        JSONObject badClimb = new JSONObject(reporting);
        badClimb.getJSONObject("values").put("disable_climb_recenter", "true");
        JSONObject badClock = new JSONObject(reporting);
        badClock.getJSONObject("values").put("clock_speedup", "true");
        String badFlag = new JSONObject(reporting).put(Settings.TOUCHPAD_COMPAT, "true").toString();
        for (String bad : new String[]{"\uFFFD{", partial.toString(), wrongType.toString(),
                badDamage.toString(), badMask.toString(), badCamera.toString(), badClimb.toString(), badClock.toString(), badFlag}) {
            int before = changes[0];
            cn.publish(GameConfig.KEY, bad);
            check(changes[0] == before + 1 && RemoteSettings.get(Settings.GAME) == null, "invalid snapshot discarded");
            cn.publish(GameConfig.KEY, reporting);
            check(changes[0] == before + 2 && RemoteSettings.get(Settings.GAME).reporting, "recovery after invalid snapshot");
        }
        check(changes[1] == 1 && RemoteSettings.get(Settings.GAME_OS) == global,
                "CN updates isolated from OS");
        int cnChanges = changes[0];
        cn.publish(null, null);
        os.publish(GameConfig.KEY, disabled);
        check(RemoteSettings.get(Settings.GAME) == null && !RemoteSettings.get(Settings.GAME_OS).needsBackend()
                && !RemoteSettings.get(Settings.GAME_OS).flag("hide_damage_text")
                && changes[0] == cnChanges + 1 && changes[1] == 2, "clear and disable notifications");
    }

    public static void main(String[] args) throws JSONException {
        FeatureRegistry registry = new FeatureRegistry();
        defaults(registry, args.length > 0 && "internal".equals(args[0]));
        backendSwitches(registry);
        serviceSync(registry);
        remoteUpdates(registry);
        Prefs local = new Prefs();
        SharedPreferences prefs = local.prefs;
        local.values.put(DeveloperMode.LEVEL_KEY, 2);
        local.values.put(Settings.REPORT_ENABLED, true);
        local.values.put("fov_value", 106.5f);
        local.values.put("daily_key", 42);
        local.values.put("disable_fog", true);
        local.values.put("auto_pickup", true);
        String names = "薄荷\n\"苹果\"";
        local.values.put(PickupRules.listKey(0), names);
        long token = registry.localCall(null, "capture_render", null, null).getLong("token");
        Bundle commands = new Bundle();
        registry.commands(prefs, commands);
        check(token > 0 && commands.getLong("render_capture") == token, "render command");
        GameConfig selected = GameConfig.decode(registry.config(prefs, Settings.GAME).encode());
        GameConfig other = GameConfig.decode(registry.config(prefs, Settings.GAME_OS).encode());
        try (MatrixCursor cn = selected.cursor(commands);
             MatrixCursor global = other.cursor(Bundle.EMPTY)) {
            check(cn.moveToFirst() && global.moveToFirst(), "both profiles");
            check(Feature.flag(cn,"qr_login") && !Feature.flag(global,"qr_login"), "CN-only login");
            check(Feature.flag(cn,"portable_daily") && cn.getInt(cn.getColumnIndexOrThrow("daily_key")) == 42, "shortcut");
            check(cn.getFloat(cn.getColumnIndexOrThrow("fov_value")) == 106.5f
                    && Feature.flag(cn,"disable_fog"), "visual settings");
            check(names.equals(cn.getString(cn.getColumnIndexOrThrow("pickup_names"))), "JSON string round trip");
            check(cn.getLong(cn.getColumnIndexOrThrow("render_capture")) == token
                    && global.getLong(global.getColumnIndexOrThrow("render_capture")) == 0, "selected game only");
        }
        Bundle report = new Bundle();
        report.putIntArray("state", new int[]{2});
        report.putIntArray("fovState", new int[8]);
        report.putIntArray("damageTextState", new int[]{1, 1});
        report.putIntArray("underwaterMaskState", new int[]{1, 0});
        report.putIntArray("cameraCollisionState", new int[]{1, 1});
        report.putIntArray("clockSpeedupState", new int[]{1, 1, 4});
        report.putIntArray("systemFpsState", new int[4]);
        registry.accept(report);
        report.putIntArray("fovState", new int[3]);
        report.putIntArray("damageTextState", new int[]{0});
        report.putIntArray("underwaterMaskState", new int[]{0, 1, 1});
        report.putIntArray("cameraCollisionState", new int[]{0});
        report.putIntArray("clockSpeedupState", new int[]{1, 0});
        registry.accept(report);
        Bundle diag = new Bundle();
        registry.diagnostics(diag);
        check(diag.getIntArray("state").length == 1, "legacy short state");
        check(diag.getIntArray("fovState").length == 8, "reject malformed state");
        check(diag.getIntArray("damageTextState")[1] == 1, "retain valid damage text state");
        check(diag.getIntArray("underwaterMaskState")[1] == 0, "retain valid underwater mask state");
        check(diag.getIntArray("cameraCollisionState")[1] == 1, "retain valid camera collision state");
        check(diag.getIntArray("clockSpeedupState")[2] == 4, "retain valid clock speedup count");
        check(!diag.containsKey("systemFpsState"), "system-only field");
        registry.clear();
        check(FovFeature.FOV_STATE.get().length == 0, "clear on region change");
        check(DamageTextFeature.DAMAGE_TEXT_STATE.get().length == 0, "clear damage text state on region change");
        check(UnderwaterMaskFeature.UNDERWATER_MASK_STATE.get().length == 0, "clear mask state on region change");
        check(CameraCollisionFeature.CAMERA_COLLISION_STATE.get().length == 0,
                "clear camera collision state on region change");
        check(ClockSpeedupFeature.CLOCK_SPEEDUP_STATE.get().length == 0, "clear clock state on region change");
        registry.register(new Feature() {
            @Override void write(FeatureConfig row) { row.put("test_key", 7); }
        });
        Bundle reset = new Bundle();
        registry.commands(prefs, reset);
        GameConfig extended = GameConfig.decode(registry.config(prefs, Settings.GAME).encode());
        try (MatrixCursor c = extended.cursor(reset)) {
            check(c.moveToFirst() && c.getInt(c.getColumnIndexOrThrow("test_key")) == 7
                    && c.getLong(c.getColumnIndexOrThrow("render_capture")) == 0, "extension and reset");
        }
        try {
            registry.register(new FovFeature());
            throw new AssertionError("duplicate field accepted");
        } catch (IllegalArgumentException expected) {
            check(expected.getMessage().contains("fovState"), "duplicate state diagnostic");
        }
        System.out.println("PASS: defaults, backend gates, JSON, binder sync and retry, remote updates, regions, commands, reports, reset, extension");
    }
}
