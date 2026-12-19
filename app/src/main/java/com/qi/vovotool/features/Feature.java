package com.qi.vovotool;

import android.content.Context;
import android.database.Cursor;
import android.os.Bundle;

/** Instances belong to one screen, controller or provider. Never retain a view in static state. */
abstract class Feature {
    final FeatureState[] states;

    Feature(FeatureState... states) {
        this.states = states;
    }

    void build(FeatureUi ui) {}
    void resume() {}
    void refresh(boolean fresh) {}
    void pause() {}
    void write(FeatureConfig config) {}
    void apply(Context context, Cursor c) {}
    // The provider checks caller identity before dispatching local-only commands.
    Bundle localCall(Context context, String method, String arg, Bundle extras) {
        return null;
    }
    void accept(Bundle report) {}
    void clear() {}
    void commands(android.content.SharedPreferences prefs, Bundle result) {}
    // A disabled channel supplies an empty bundle so a feature can cancel pending requests.
    void applyCommands(Cursor config, Bundle commands) {}
    void beforeReport(Cursor c) {}
    void poll(Cursor c, Bundle report, CaptureController controller) {}

    static Bundle setFlag(Context context, String key, String value, boolean sync) {
        if (!"true".equals(value) && !"false".equals(value))
            throw new IllegalArgumentException("Expected true or false");
        android.content.SharedPreferences.Editor editor =
                Settings.preferences(context).edit().putBoolean(key, Boolean.parseBoolean(value));
        if (sync)
            editor.commit();
        else
            editor.apply();
        return Bundle.EMPTY;
    }

    static boolean flag(Cursor c, String key) {
        return c.getInt(c.getColumnIndexOrThrow(key)) != 0;
    }
}
