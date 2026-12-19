package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.os.Bundle;
import android.widget.TextView;

final class GraphicsFeature extends Feature {
    static final FeatureState GRAPHICS_STATE =
            new FeatureState("graphicsState", 21, NativeBridge::graphicsState);
    GraphicsFeature() {
        super(GRAPHICS_STATE);
    }
    private TextView graphicsState;
    private SharedPreferences prefs;

    @Override
    void build(FeatureUi ui) {
        prefs = ui.prefs;
        graphicsState = ui.reportOnly(GraphicsSettings.add(ui.activity, ui.graphics, ui.prefs, ui.style));
    }

    @Override
    void refresh(boolean fresh) {
        graphicsState.setText(GraphicsSettings.status(GRAPHICS_STATE.get(),
                RenderProbeFeature.RENDER_STATE.get(), ConfigProvider.lastSystemFpsState,
                prefs.getBoolean("system_fps_unlock", false), fresh));
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("graphics_enabled", p.getBoolean("graphics_enabled", false));
        config.put("render_path", p.getInt("render_path", 3));
    }

    @Override
    void apply(Context context, Cursor c) {
        GraphicsSettings.configure(context, c);
    }

    @Override
    Bundle localCall(Context context, String method, String arg, Bundle extras) {
        if ("graphics_config".equals(method)) {
            SharedPreferences p = Settings.preferences(context);
            Bundle result = new Bundle();
            for (String key : GraphicsSettings.KEYS) {
                if (!p.contains(key))
                    continue;
                if ("graphics_enabled".equals(key) || "render_resolution".equals(key)
                        || "effect_enhance".equals(key) || "system_fps_unlock".equals(key))
                    result.putBoolean(key, p.getBoolean(key, false));
                else
                    result.putInt(key, p.getInt(key, 0));
            }
            result.putInt("render_path", p.getInt("render_path", 3));
            return result;
        }
        if ("set_graphics".equals(method) && extras != null) {
            SharedPreferences p = Settings.preferences(context);
            int[] n = GraphicsSettings.screen(context);
            int w = extras.getInt("render_width", p.getInt("render_width", n[0] & ~3)),
                h = extras.getInt("render_height", p.getInt("render_height", n[1] & ~3));
            int fps = extras.getInt("target_fps", p.getInt("target_fps", 0)),
                veg = extras.getInt("veg_percent", p.getInt("veg_percent", 100));
            boolean res = extras.getBoolean("render_resolution", p.getBoolean("render_resolution", false));
            String error = GraphicsSettings.validate(w, h, n[0], n[1], fps, veg, res);
            if (error != null)
                throw new IllegalArgumentException(error);
            p.edit().putBoolean("graphics_enabled",
                            extras.getBoolean("graphics_enabled", p.getBoolean("graphics_enabled", false)))
                    .putBoolean("render_resolution", res)
                    .putInt("render_width", w)
                    .putInt("render_height", h)
                    .putInt("target_fps", fps)
                    .putBoolean("system_fps_unlock",
                            extras.getBoolean("system_fps_unlock", p.getBoolean("system_fps_unlock", false)))
                    .putInt("veg_percent", veg)
                    .putBoolean("effect_enhance",
                            extras.getBoolean("effect_enhance", p.getBoolean("effect_enhance", false)))
                    .commit();
            return Bundle.EMPTY;
        }
        return null;
    }
}
