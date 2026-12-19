package com.qi.vovotool;

import static com.qi.vovotool.GraphicsSettings.*;

import android.content.Context;
import android.content.SharedPreferences;
import android.widget.LinearLayout;
import android.widget.Switch;

final class EffectsFeature extends Feature {
    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("effect_enhance", p.getBoolean("effect_enhance", false));
    }

    static final class Controls {
        Switch effects;

        Controls(Context c, SharedPreferences p, LinearLayout root, MaterialUi ui) {
            LinearLayout parent = ui.card(root);
            effects = toggle(c, parent, "特效增强", p.getBoolean("effect_enhance", false));
            label(c, parent, "提高部分特效渲染尺寸，会增加 GPU 负载。", 14);
        }
    }
}
