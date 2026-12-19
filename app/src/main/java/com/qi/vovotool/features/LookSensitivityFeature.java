package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.os.Bundle;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.Toast;

final class LookSensitivityFeature extends Feature {
    static final FeatureState LOOK_STATE = new FeatureState("lookState", 12, NativeBridge::lookState);
    LookSensitivityFeature() {
        super(LOOK_STATE);
    }

    @Override
    void build(FeatureUi ui) {
        MainActivity activity = ui.activity;
        SharedPreferences prefs = ui.prefs;
        LinearLayout layout = ui.card(ui.controls);
        ui.text(layout, "镜头速度", 20);
        EditText mouse =
                activity.number(layout, "镜头基础倍率（默认 0.02）", prefs.getFloat("mouse_scale", .02f));
        EditText touchpad =
                activity.number(layout, "触控板独立倍率（默认 0.25）", prefs.getFloat("touchpad_gain", .25f));
        mouse.setId(R.id.mouse_scale);
        touchpad.setId(R.id.touchpad_gain);
        ui.button(layout, "保存速度", v -> {
            try {
                float m = Float.parseFloat(mouse.getText().toString()),
                      t = Float.parseFloat(touchpad.getText().toString());
                if (!Float.isFinite(m) || m < .0001f || m > 2 || !Float.isFinite(t) || t < .05f || t > 2)
                    throw new IllegalArgumentException();
                prefs.edit().putFloat("mouse_scale", m).putFloat("touchpad_gain", t).apply();
                Toast.makeText(activity, "镜头速度已保存，无需重启游戏", Toast.LENGTH_SHORT).show();
            } catch (Exception e) {
                Toast.makeText(activity, "基础倍率范围 0.0001～2；触控板倍率范围 0.05～2", Toast.LENGTH_LONG)
                        .show();
            }
        });
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("mouse_scale", p.getFloat("mouse_scale", 0.02f));
        config.put("touchpad_gain", p.getFloat("touchpad_gain", 0.25f));
    }

    @Override
    void commands(SharedPreferences prefs, Bundle result) {
        result.putLong("look_refresh", lookRefreshToken);
    }

    @Override
    void beforeReport(Cursor c) {
        NativeBridge.requestLookRefresh(c.getLong(c.getColumnIndexOrThrow("look_refresh")));
    }

    private volatile long lookRefreshToken;

    @Override
    void clear() {
        lookRefreshToken = 0;
    }

    @Override
    Bundle localCall(Context context, String method, String arg, Bundle extras) {
        if ("recalculate_look".equals(method)) {
            lookRefreshToken = System.currentTimeMillis();
            Bundle result = new Bundle();
            result.putLong("token", lookRefreshToken);
            return result;
        }
        return null;
    }
}
