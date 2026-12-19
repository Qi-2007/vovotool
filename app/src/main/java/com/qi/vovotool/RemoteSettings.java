package com.qi.vovotool;

import android.content.SharedPreferences;
import android.util.Log;
import java.util.concurrent.ConcurrentHashMap;
import java.util.function.Function;

/** Injected processes keep only the framework's read-only preferences and the decoded snapshot. */
final class RemoteSettings implements SharedPreferences.OnSharedPreferenceChangeListener {
    private static final ConcurrentHashMap<String, RemoteSettings> profiles = new ConcurrentHashMap<>();
    private final SharedPreferences prefs;
    private volatile GameConfig current;
    private volatile Runnable changed;

    private RemoteSettings(SharedPreferences prefs) {
        this.prefs = prefs;
        prefs.registerOnSharedPreferenceChangeListener(this);
        reload();
    }

    static void bind(String game, Function<String, SharedPreferences> open) {
        try {
            profiles.put(game, new RemoteSettings(open.apply(Settings.group(game))));
        } catch (RuntimeException error) {
            Log.w("vovotool", "Remote settings unavailable for " + game, error);
        }
    }

    static GameConfig get(String game) {
        RemoteSettings profile = game == null ? null : profiles.get(game);
        return profile == null ? null : profile.current;
    }

    static void listen(String game, Runnable changed) {
        RemoteSettings profile = profiles.get(game);
        if (profile != null) profile.changed = changed;
    }

    @Override public void onSharedPreferenceChanged(SharedPreferences prefs, String key) {
        if (key == null || GameConfig.KEY.equals(key)) {
            reload();
            Runnable callback = changed;
            if (callback != null) callback.run();
        }
    }

    private synchronized void reload() {
        try {
            String raw = prefs.getString(GameConfig.KEY, null);
            current = raw == null ? null : GameConfig.decode(raw);
        } catch (Exception error) {
            current = null;
            Log.w("vovotool", "Invalid remote settings", error);
        }
    }
}
