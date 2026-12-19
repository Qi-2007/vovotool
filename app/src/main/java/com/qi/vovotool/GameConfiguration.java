package com.qi.vovotool;

import android.content.Context;
import android.database.Cursor;

/** One configuration path for initial game startup and subsequent live updates. */
final class GameConfiguration {
    private GameConfiguration() {}
    private static final FeatureRegistry FEATURES = new FeatureRegistry();
    static void load(Context context) {
        try (Cursor c = context.getContentResolver().query(Settings.URI, null, null, null, null)) {
            if (c != null && c.moveToFirst())
                apply(context, c);
            else
                Settings.requestConfigurationWakeup(context);
        } catch (Exception error) {
            Settings.requestConfigurationWakeup(context);
            android.util.Log.w(
                    "vovotool", "Startup configuration unavailable; will retry on game resume", error);
        }
    }
    static void apply(Context context, Cursor c) {
        FEATURES.apply(context, c);
    }
}
