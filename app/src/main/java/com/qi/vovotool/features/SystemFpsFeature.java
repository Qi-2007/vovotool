package com.qi.vovotool;

import static com.qi.vovotool.GraphicsSettings.*;

import android.content.Context;
import android.content.SharedPreferences;
import android.view.View;
import android.widget.AdapterView;
import android.widget.LinearLayout;
import android.widget.Spinner;
import android.widget.Switch;
import android.widget.TextView;

final class SystemFpsFeature extends Feature {
    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("system_fps_unlock", p.getBoolean("system_fps_unlock", false));
    }

    static final class Controls {
        Switch systemUnlock;

        Controls(Context c, SharedPreferences p, LinearLayout parent, Spinner fps) {
            systemUnlock = toggle(
                    c, parent, "解除HyperOS对于原神的帧率限制", p.getBoolean("system_fps_unlock", false));
            int panelMax = HyperOs.panelMaxHz(c);
            TextView systemHint = label(c, parent, "", 14);
            Runnable syncSystemHint = ()
                    -> systemHint.setText(
                            SystemFpsPolicy.describe(FPS[Math.max(0, fps.getSelectedItemPosition())], panelMax)
                            + "。需在 LSPosed 中同时勾选 com.miui.powerkeeper。");
            fps.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener() {
                public void onItemSelected(AdapterView<?> list, android.view.View view, int position, long id) {
                    syncSystemHint.run();
                }
                public void onNothingSelected(AdapterView<?> list) {}
            });
            syncSystemHint.run();
            if (!HyperOs.detected()) {
                systemUnlock.setVisibility(android.view.View.GONE);
                systemHint.setVisibility(android.view.View.GONE);
            }
        }
    }
}
