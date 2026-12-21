package com.qi.vovotool;

import android.database.MatrixCursor;
import android.os.Bundle;
import java.util.Iterator;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.function.BiFunction;
import org.json.JSONException;
import org.json.JSONObject;

/** A complete, versioned set of effective settings. Live endpoints and commands stay out of storage. */
final class GameConfig {
    static final String KEY = "config_v1";
    private final Map<String, Object> values;
    final boolean reporting, touchpad;

    GameConfig(Map<String, Object> values, boolean reporting, boolean touchpad) {
        this.values = values;
        this.reporting = reporting && number(DeveloperMode.LEVEL_KEY) == 2;
        this.touchpad = touchpad;
    }

    boolean needsBackend() { return reporting || touchpad; }
    Bundle exchange(BiFunction<String, Bundle, Bundle> send, Bundle report) {
        if (!needsBackend()) return Bundle.EMPTY;
        return send.apply(touchpad ? Settings.TOUCHPAD_COMPAT : null, reporting ? report : null);
    }
    boolean flag(String key) { return number(key) != 0; }
    int number(String key) { return ((Number) values.get(key)).intValue(); }

    String encode() throws JSONException {
        return new JSONObject().put("values", new JSONObject(values))
                .put(Settings.REPORT_ENABLED, reporting).put(Settings.TOUCHPAD_COMPAT, touchpad).toString();
    }

    static GameConfig decode(String raw) throws JSONException {
        JSONObject data = new JSONObject(raw);
        JSONObject row = data.getJSONObject("values");
        Map<String, Object> values = new LinkedHashMap<>();
        for (Iterator<String> keys = row.keys(); keys.hasNext();) {
            String key = keys.next();
            values.put(key, row.get(key));
        }
        // Older config_v1 snapshots may lack newer opt-in switches.
        values.putIfAbsent(DamageTextFeature.KEY, 0);
        values.putIfAbsent(UnderwaterMaskFeature.KEY, 0);
        values.putIfAbsent(CameraCollisionFeature.KEY, 0);
        values.putIfAbsent(ClimbRecenterFeature.KEY, 0);
        values.putIfAbsent(ClockSpeedupFeature.KEY, 0);
        // Reject partial updates and malformed snapshots before enabling either channel.
        for (String key : FeatureConfig.COLUMNS) {
            Object value = values.get(key);
            if ("pickup_names".equals(key) ? !(value instanceof String) : !(value instanceof Number))
                throw new IllegalArgumentException("Invalid setting " + key);
        }
        if (!(data.get(Settings.REPORT_ENABLED) instanceof Boolean)
                || !(data.get(Settings.TOUCHPAD_COMPAT) instanceof Boolean)
                || !(values.get(DeveloperMode.LEVEL_KEY) instanceof Integer))
            throw new IllegalArgumentException("Invalid background permissions");
        return new GameConfig(values, data.getBoolean(Settings.REPORT_ENABLED), data.getBoolean(Settings.TOUCHPAD_COMPAT));
    }

    MatrixCursor cursor(Bundle runtime) {
        Map<String, Object> row = new LinkedHashMap<>(values);
        row.put("proxy_port", touchpad ? runtime.getInt("proxy_port") : 0);
        row.put("proxy_token", touchpad ? runtime.getString("proxy_token", "") : "");
        row.put("look_refresh", reporting ? runtime.getLong("look_refresh") : 0L);
        row.put("render_capture", reporting ? runtime.getLong("render_capture") : 0L);
        MatrixCursor cursor = new MatrixCursor(row.keySet().toArray(new String[0]), 1);
        cursor.addRow(row.values().toArray());
        return cursor;
    }
}
