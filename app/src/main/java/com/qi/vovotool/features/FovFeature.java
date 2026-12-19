package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.graphics.Color;
import android.text.InputType;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.Switch;
import android.widget.TextView;
import android.widget.Toast;

final class FovFeature extends Feature {
    static final FeatureState FOV_STATE = new FeatureState("fovState", 8, NativeBridge::fovState);
    FovFeature() {
        super(FOV_STATE);
    }
    private TextView fovState;
    static final String FOV_ENABLED = "fov_enabled", FOV_VALUE = "fov_value",
                        FOV_PRESERVE_AIM = "fov_preserve_aim";
    static final float FOV_MIN = 15f, FOV_MAX = 170f, FOV_DEFAULT = 90f;

    @Override
    void build(FeatureUi ui) {
        Context c = ui.activity;
        SharedPreferences p = ui.prefs;
        LinearLayout parent = ui.card(ui.other);
        text(c, parent, "视场角修改（广角）", 22);
        Switch fovEnabled = toggle(c, parent, "启用视场角修改", p.getBoolean(FOV_ENABLED, false));
        fovEnabled.setOnCheckedChangeListener(
                (v, checked) -> p.edit().putBoolean(FOV_ENABLED, checked).apply());
        text(c, parent, "目标视场角（15～170 度，默认 90）", 16);
        EditText fovValue = new EditText(c);
        fovValue.setInputType(InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL);
        fovValue.setTextColor(Color.WHITE);
        fovValue.setText(number(p.getFloat(FOV_VALUE, FOV_DEFAULT)));
        parent.addView(fovValue);
        Switch preserveAim = toggle(
                c, parent, "保留瞄准/近景镜头（原视场角 ≤30° 不修改）", p.getBoolean(FOV_PRESERVE_AIM, true));
        preserveAim.setOnCheckedChangeListener(
                (v, checked) -> p.edit().putBoolean(FOV_PRESERVE_AIM, checked).apply());
        text(c, parent, "同时作用于游戏主镜头与脚本镜头，保存后约 1 秒生效。", 14);
        Button save = new Button(c);
        save.setText("保存目标视场角");
        parent.addView(save);
        save.setOnClickListener(v -> {
            try {
                float value = Float.parseFloat(fovValue.getText().toString().trim());
                String error = validateFov(value);
                if (error != null) {
                    Toast.makeText(c, error, Toast.LENGTH_LONG).show();
                    return;
                }
                p.edit().putFloat(FOV_VALUE, value)
                        .putBoolean(FOV_ENABLED, fovEnabled.isChecked())
                        .putBoolean(FOV_PRESERVE_AIM, preserveAim.isChecked())
                        .apply();
                Toast.makeText(c, "视场角设置已保存", Toast.LENGTH_SHORT).show();
            } catch (NumberFormatException error) {
                Toast.makeText(c, "请输入有效的视场角度数", Toast.LENGTH_SHORT).show();
            }
        });
        fovState = text(c, parent, "视场角修改等待游戏连接", 14);
    }

    @Override
    void refresh(boolean fresh) {
        fovState.setText(fovStatus(FOV_STATE.get()));
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("fov_enabled", p.getBoolean(FOV_ENABLED, false));
        config.put("fov_value", p.getFloat(FOV_VALUE, FOV_DEFAULT));
        config.put("fov_preserve_aim", p.getBoolean(FOV_PRESERVE_AIM, true));
    }

    @Override
    void apply(Context context, Cursor c) {
        NativeBridge.configureFov(flag(c, "fov_enabled"), c.getFloat(c.getColumnIndexOrThrow("fov_value")),
                flag(c, "fov_preserve_aim"));
    }

    static String validateFov(float value) {
        if (!Float.isFinite(value) || value < FOV_MIN || value > FOV_MAX)
            return "目标视场角范围 15～170 度";
        return null;
    }
    private static String number(float value) {
        return value == Math.rint(value) ? Integer.toString(Math.round(value)) : Float.toString(value);
    }
    private static String statusTarget(int milli) {
        if (milli % 1000 == 0)
            return Integer.toString(milli / 1000);
        return String.format(java.util.Locale.US, "%.1f", milli / 1000f);
    }
    static String fovStatus(int[] s) {
        if (s.length != 8)
            return "视场角修改等待游戏连接";
        if (s[0] < 0)
            return "视场角修改适配失败，本次未启用（状态 " + s[0] + "）";
        if (s[1] == 0)
            return "视场角修改保持原样";
        if (s[0] != 1)
            return "视场角修改等待游戏加载";
        return "视场角修改已启用 · 目标 " + statusTarget(s[2]) + "°" + (s[3] != 0 ? " · 保留瞄准镜头" : "");
    }
    private static TextView text(Context c, LinearLayout parent, String value, int size) {
        TextView t = new TextView(c);
        t.setText(value);
        t.setTextColor(Color.WHITE);
        t.setTextSize(size);
        int inset = Math.round(8 * c.getResources().getDisplayMetrics().density);
        t.setPadding(0, inset, 0, inset);
        parent.addView(t);
        return t;
    }
    private static Switch toggle(Context c, LinearLayout parent, String title, boolean checked) {
        Switch s = new Switch(c);
        s.setText(title);
        s.setTextColor(Color.WHITE);
        s.setChecked(checked);
        parent.addView(s);
        return s;
    }
}
