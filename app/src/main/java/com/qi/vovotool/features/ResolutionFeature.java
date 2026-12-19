package com.qi.vovotool;

import static com.qi.vovotool.GraphicsSettings.*;

import android.content.Context;
import android.content.SharedPreferences;
import android.text.Editable;
import android.text.TextWatcher;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.SeekBar;
import android.widget.Switch;
import android.widget.TextView;

final class ResolutionFeature extends Feature {
    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("render_resolution", p.getBoolean("render_resolution", false));
        config.put("render_width", p.getInt("render_width", 0));
        config.put("render_height", p.getInt("render_height", 0));
    }

    static final class Controls {
        Switch resolution;
        EditText width, height;

        Controls(Context c, SharedPreferences p, LinearLayout root, MaterialUi ui, int[] n) {
            LinearLayout parent = ui.card(root);
            resolution = toggle(c, parent, "自定义渲染分辨率", p.getBoolean("render_resolution", false));
            width = integer(c, parent, "渲染宽度", p.getInt("render_width", n[0] & ~3));
            height = integer(c, parent, "渲染高度", p.getInt("render_height", n[1] & ~3));
            int minimumPercent =
                    Math.min(100, Math.max((1280 * 100 + n[0] - 1) / n[0], (720 * 100 + n[1] - 1) / n[1]));
            final int minimum = ((minimumPercent + 4) / 5) * 5;
            TextView scaleLabel = label(c, parent, "", 16);
            SeekBar scale = new SeekBar(c);
            scale.setMax((100 - minimum) / 5);
            scale.setKeyProgressIncrement(1);
            scale.setEnabled(minimum < 100);
            scale.setContentDescription("渲染分辨率比例");
            parent.addView(scale);
            label(c, parent,
                    "宽高同比例缩放，步进 5%，范围 " + minimum
                            + "%～100%。也可手动输入宽高。注意游戏图像设置中的后期效果不要设置成低！",
                    14);
            boolean[] scaling = {false};
            Runnable syncScale = () -> {
                try {
                    int w = Integer.parseInt(width.getText().toString().trim()),
                        h = Integer.parseInt(height.getText().toString().trim());
                    int percent = Math.max(
                            minimum, Math.min(100, Math.round(((float) w / n[0] + (float) h / n[1]) * 10) * 5));
                    scale.setProgress((percent - minimum) / 5);
                    boolean exact = w == ((n[0] * percent / 100) & ~3) && h == ((n[1] * percent / 100) & ~3);
                    scaleLabel.setText("渲染比例：" + (exact ? percent + "%" : "自定义") + " · " + w + "×" + h);
                } catch (NumberFormatException e) {
                    scaleLabel.setText("渲染比例：自定义（请输入宽高）");
                }
            };
            scale.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener() {
                public void onStartTrackingTouch(SeekBar s) {}
                public void onStopTrackingTouch(SeekBar s) {
                    onProgressChanged(s, s.getProgress(), true);
                }
                public void onProgressChanged(SeekBar s, int value, boolean user) {
                    if (!user)
                        return;
                    int percent = minimum + value * 5;
                    scaling[0] = true;
                    width.setText(Integer.toString((n[0] * percent / 100) & ~3));
                    height.setText(Integer.toString((n[1] * percent / 100) & ~3));
                    scaling[0] = false;
                    syncScale.run();
                }
            });
            TextWatcher dimensions = new TextWatcher() {
                public void beforeTextChanged(CharSequence s, int start, int count, int after) {}
                public void onTextChanged(CharSequence s, int start, int before, int count) {}
                public void afterTextChanged(Editable s) {
                    if (!scaling[0])
                        syncScale.run();
                }
            };
            width.addTextChangedListener(dimensions);
            height.addTextChangedListener(dimensions);
            syncScale.run();
        }
    }
}
