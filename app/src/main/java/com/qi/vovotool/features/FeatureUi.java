package com.qi.vovotool;

import android.content.SharedPreferences;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.Switch;
import android.widget.TextView;
import java.util.ArrayList;
import java.util.List;

final class FeatureUi {
    final MainActivity activity;
    final SharedPreferences prefs;
    final MaterialUi style;
    final LinearLayout graphics, controls, portable, other, experimental;
    final ShortcutRecorder shortcuts;
    final TextView connection;
    private final List<View> reportViews = new ArrayList<>();

    FeatureUi(MainActivity activity, SharedPreferences prefs, MaterialUi style, LinearLayout[] categories,
            LinearLayout module) {
        this.activity = activity;
        this.prefs = prefs;
        this.style = style;
        graphics = categories[0];
        controls = categories[1];
        portable = categories[2];
        other = categories[3];
        experimental = categories[4];
        shortcuts = new ShortcutRecorder(activity, prefs);
        reportOnly(text(module, "模块状态", 14));
        connection = reportOnly(text(module, "等待游戏连接", 20));
    }

    <T extends View> T reportOnly(T view) {
        reportViews.add(view);
        view.setVisibility(View.GONE);
        return view;
    }
    TextView reportStatus(LinearLayout parent) {
        return reportOnly(text(parent, "", 14));
    }
    void showReports(boolean enabled) {
        for (View view : reportViews) view.setVisibility(enabled ? View.VISIBLE : View.GONE);
    }

    LinearLayout card(LinearLayout parent) {
        return style.card(parent);
    }
    TextView text(LinearLayout parent, String title, int size) {
        return activity.text(parent, title, size);
    }
    Button button(LinearLayout parent, String title, View.OnClickListener click) {
        return activity.button(parent, title, click);
    }
    Switch toggle(LinearLayout parent, String label, String key, boolean initial) {
        Switch toggle = new Switch(activity);
        toggle.setText(label);
        toggle.setChecked(prefs.getBoolean(key, initial));
        toggle.setOnCheckedChangeListener((view, checked) -> {
            if (prefs.getBoolean(key, initial) != checked) prefs.edit().putBoolean(key, checked).apply();
        });
        parent.addView(toggle);
        return toggle;
    }
}
