package com.qi.vovotool;

import android.app.Activity;
import android.content.SharedPreferences;
import android.view.KeyEvent;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.Toast;
import java.util.LinkedHashMap;
import java.util.Map;

final class ShortcutRecorder {
    private final Map<String, Button> buttons = new LinkedHashMap<>();
    private final Activity activity;
    private final SharedPreferences prefs;
    private String recordingFeature;
    private int recordedRelease;

    ShortcutRecorder(Activity activity, SharedPreferences prefs) {
        this.activity = activity;
        this.prefs = prefs;
    }
    void add(FeatureUi ui, LinearLayout layout, String feature) {
        Button button = ui.button(layout, "设置快捷键 · " + featureShortcut(feature), v -> {
            cancel();
            recordingFeature = feature;
            buttons.get(feature).setText("请按快捷键（Esc 取消）");
        });
        buttons.put(feature, button);
    }
    void cancel() {
        recordingFeature = null;
        for (String key : buttons.keySet()) buttons.get(key).setText("设置快捷键 · " + featureShortcut(key));
    }
    void pause() {
        cancel();
        recordedRelease = 0;
    }

    private String featureShortcut(String feature) {
        return Shortcut.label(prefs.getInt(feature + "_key", Shortcut.defaultKey(feature)),
                prefs.getInt(feature + "_meta", 0));
    }
    boolean dispatch(KeyEvent event) {
        int code = event.getKeyCode();
        if (event.getAction() == KeyEvent.ACTION_UP && recordedRelease == code) {
            recordedRelease = 0;
            return true;
        }
        if (recordingFeature == null)
            return false;
        if (event.getAction() != KeyEvent.ACTION_DOWN || KeyEvent.isModifierKey(code))
            return true;
        if (code == KeyEvent.KEYCODE_ESCAPE || code == KeyEvent.KEYCODE_BACK) {
            recordedRelease = code;
            cancel();
            return true;
        }
        if (!Shortcut.supported(code)) {
            Toast.makeText(activity, "请换一个普通按键或组合键", Toast.LENGTH_SHORT).show();
            return true;
        }
        String target = recordingFeature;
        int meta = Shortcut.modifiers(event);
        for (String other : buttons.keySet()) {
            if (other.equals(target))
                continue;
            if (code == prefs.getInt(other + "_key", Shortcut.defaultKey(other))
                    && meta == (prefs.getInt(other + "_meta", 0) & Shortcut.META_MASK)) {
                recordedRelease = code;
                Toast.makeText(activity, "与另一项功能的快捷键重复，请换一个", Toast.LENGTH_SHORT).show();
                return true;
            }
        }
        prefs.edit().putInt(target + "_key", code).putInt(target + "_meta", meta).apply();
        recordedRelease = code;
        cancel();
        Toast.makeText(activity, "已保存：" + featureShortcut(target), Toast.LENGTH_SHORT).show();
        return true;
    }
}
