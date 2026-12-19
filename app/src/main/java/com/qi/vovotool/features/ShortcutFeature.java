package com.qi.vovotool;

import android.content.SharedPreferences;
import android.database.Cursor;
import android.view.KeyEvent;

abstract class ShortcutFeature extends Feature {
    private final String id;
    private volatile int code, modifiers;
    private int held;

    ShortcutFeature(String id, FeatureState state) {
        super(state);
        this.id = id;
        code = Shortcut.defaultKey(id);
    }

    abstract boolean key(boolean down);

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("portable_" + id, Settings.effective(p, "portable_" + id, true));
        config.put(id + "_key", p.getInt(id + "_key", Shortcut.defaultKey(id)));
        config.put(id + "_meta", p.getInt(id + "_meta", 0) & Shortcut.META_MASK);
    }

    final void readShortcut(Cursor c) {
        code = c.getInt(c.getColumnIndexOrThrow(id + "_key"));
        modifiers = c.getInt(c.getColumnIndexOrThrow(id + "_meta"));
    }

    final String label(SharedPreferences p) {
        return Shortcut.label(p.getInt(id + "_key", Shortcut.defaultKey(id)), p.getInt(id + "_meta", 0));
    }

    final boolean consumeHeld(int action, int pressed) {
        if (held == 0 || held != pressed)
            return false;
        if (action == KeyEvent.ACTION_UP) {
            held = 0;
            key(false);
        }
        return true;
    }

    final boolean press(int pressed, KeyEvent event) {
        if (pressed != code || Shortcut.modifiers(event) != modifiers || !key(true))
            return false;
        held = pressed;
        return true;
    }

    void focusLost() {
        held = 0;
    }
}
