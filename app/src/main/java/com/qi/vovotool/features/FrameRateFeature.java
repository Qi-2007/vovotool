package com.qi.vovotool;

import static com.qi.vovotool.GraphicsSettings.*;

import android.content.Context;
import android.content.SharedPreferences;
import android.widget.ArrayAdapter;
import android.widget.LinearLayout;
import android.widget.Spinner;

final class FrameRateFeature extends Feature {
    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("target_fps", p.getInt("target_fps", 0));
    }

    static final class Controls {
        final LinearLayout parent;
        final Spinner fps;

        Controls(Context c, SharedPreferences p, LinearLayout root, MaterialUi ui) {
            parent = ui.card(root);
            label(c, parent, "帧率上限", 16);
            fps = new Spinner(c);
            String[] names = new String[FPS.length];
            int selection = 0;
            for (int i = 0; i < FPS.length; i++) {
                names[i] = FPS[i] == 0 ? "跟随游戏" : FPS[i] + " FPS";
                if (FPS[i] == p.getInt("target_fps", 0))
                    selection = i;
            }
            ArrayAdapter<String> adapter = new ArrayAdapter<>(c, android.R.layout.simple_spinner_item, names);
            adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
            fps.setAdapter(adapter);
            fps.setSelection(selection);
            parent.addView(fps);
            label(c, parent, "实际帧率取决于设备和游戏负载", 14);
        }
    }
}
