package com.qi.vovotool;

import static com.qi.vovotool.GraphicsSettings.*;

import android.content.Context;
import android.content.SharedPreferences;
import android.widget.LinearLayout;
import android.widget.SeekBar;
import android.widget.TextView;

final class VegetationFeature extends Feature {
    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("veg_percent", p.getInt("veg_percent", 100));
    }

    static final class Controls {
        SeekBar veg;

        Controls(Context c, SharedPreferences p, LinearLayout root, MaterialUi ui) {
            LinearLayout parent = ui.card(root);
            TextView vegLabel = label(c, parent, "植被及关联距离：" + p.getInt("veg_percent", 100) + "%", 16);
            veg = new SeekBar(c);
            veg.setMax(18);
            veg.setProgress((p.getInt("veg_percent", 100) - 10) / 5);
            parent.addView(veg);
            veg.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
                public void onStartTrackingTouch(SeekBar s) {}
                public void onStopTrackingTouch(SeekBar s) {}
                public void onProgressChanged(SeekBar s, int value, boolean user) {
                    vegLabel.setText("植被及关联距离：" + (10 + value * 5) + "%（100% 为游戏原值）");
                }
            });
            label(c, parent, "距离设置也影响地形、阴影、视距和部分纹理预算。游戏原值为100%", 14);
        }
    }
}
