package com.qi.vovotool;

import android.content.SharedPreferences;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.Switch;
import android.widget.TextView;

final class FeatureUi {
    final MainActivity activity;
    final SharedPreferences prefs;
    final MaterialUi style;
    final LinearLayout graphics, controls, portable, other, experimental;
    final ShortcutRecorder shortcuts;
    final TextView connection;

    FeatureUi(MainActivity activity, SharedPreferences prefs, MaterialUi style, LinearLayout[] categories,
            TextView connection) {
        this.connection = connection;
        this.activity = activity;
        this.prefs = prefs;
        this.style = style;
        graphics = categories[0];
        controls = categories[1];
        portable = categories[2];
        other = categories[3];
        experimental = categories[4];
        shortcuts = new ShortcutRecorder(activity, prefs);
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
        toggle.setOnCheckedChangeListener((view, checked) -> prefs.edit().putBoolean(key, checked).apply());
        parent.addView(toggle);
        return toggle;
    }
}
