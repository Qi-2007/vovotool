package com.qi.vovotool;

import android.app.Activity;
import android.database.Cursor;
import android.os.Bundle;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.Looper;
import android.util.Log;
import android.view.KeyEvent;
import android.view.MotionEvent;

public final class CaptureController {
    private static CaptureController current;
    private final Activity activity;
    private final Handler main = new Handler(Looper.getMainLooper());
    private final HandlerThread thread = new HandlerThread("vovotoolConfig");
    private final Handler background;
    private final String game;
    private GameConfig applied;
    private Bundle runtime = Bundle.EMPTY;
    private volatile boolean stopped;
    private volatile boolean enabled, capture;
    private final FeatureRegistry features = new FeatureRegistry();
    private final KeyboardFeature keyboard;

    private CaptureController(Activity activity) {
        this.activity = activity;
        game = activity.getPackageName();
        keyboard = new KeyboardFeature(activity);
        features.focus.start(activity);
        thread.start();
        background = new Handler(thread.getLooper());
        RemoteSettings.listen(game, this::refresh);
        refresh();
        main.post(captureLoop);
    }
    public static synchronized void connect(Activity activity) {
        if (!Settings.isGame(activity.getPackageName()))
            return;
        if (current != null && current.activity == activity)
            return;
        if (current != null)
            current.stop();
        current = new CaptureController(activity);
    }
    public static synchronized void disconnect(Activity activity) {
        if (current != null && current.activity == activity) {
            current.stop();
            current = null;
        }
    }
    private void stop() {
        stopped = true;
        RemoteSettings.listen(game, null);
        main.removeCallbacksAndMessages(null);
        background.removeCallbacksAndMessages(null);
        keyboard.leftAlt.clear();
        features.pointer.stop();
        NativeBridge.setCaptureState(false, false);
        thread.quitSafely();
    }
    private final Runnable tick = this::update;

    private void refresh() {
        if (stopped) return;
        background.removeCallbacks(tick);
        background.post(tick);
    }

    private void update() {
        if (stopped) return;
        background.removeCallbacks(tick);
        GameConfig config = RemoteSettings.get(game);
        if (config == null) {
            if (applied != null && applied.touchpad) apply(applied, Bundle.EMPTY);
            applied = null;
            runtime = Bundle.EMPTY;
            return;
        }
        boolean daily = config.flag("portable_daily");
        try {
            if (config != applied) {
                if (applied == null || applied.touchpad != config.touchpad || applied.reporting != config.reporting)
                    runtime = Bundle.EMPTY;
                apply(config, runtime);
                applied = config;
            }
            Bundle report = null;
            if (config.reporting) {
                try (Cursor cursor = config.cursor(runtime)) {
                    cursor.moveToFirst();
                    report = features.collect(cursor, this);
                }
            }
            if (daily) features.daily.notifyLocally(report, this);
            if (config.needsBackend() && !stopped && config == RemoteSettings.get(game))
                exchange(config, report);
        } catch (RuntimeException error) {
            Log.w("vovotool", "Unable to apply game settings", error);
        }
        // Local reward notices need a timer too, but never require a provider connection.
        if (!stopped && config == RemoteSettings.get(game) && (config.needsBackend() || daily))
            background.postDelayed(tick, 1000);
    }

    private void apply(GameConfig config, Bundle values) {
        try (Cursor cursor = config.cursor(values)) {
            cursor.moveToFirst();
            enabled = config.flag("enabled");
            capture = config.flag("capture");
            features.apply(activity, cursor, config.reporting ? values : Bundle.EMPTY);
        }
    }

    private void exchange(GameConfig config, Bundle report) {
        Bundle next;
        boolean deferred;
        try {
            next = config.exchange((arg, data) ->
                    activity.getContentResolver().call(Settings.URI, "exchange", arg, data), report);
            if (next == null) throw new IllegalStateException("Runtime provider unavailable");
            deferred = config.touchpad && next.getBoolean("start_deferred");
        } catch (RuntimeException error) {
            Log.w("vovotool", "Optional runtime connection unavailable", error);
            deferred = true;
            next = Bundle.EMPTY;
        }
        if (deferred) {
            main.post(() -> {
                if (!stopped && config == RemoteSettings.get(game)) Settings.requestConfigurationWakeup(activity);
            });
        }
        if (stopped || config != RemoteSettings.get(game)) return;
        if (!sameRuntime(runtime, next)) {
            apply(config, next);
            runtime = next;
        }
    }

    private static boolean sameRuntime(Bundle previous, Bundle next) {
        if (previous.size() != next.size()) return false;
        for (String key : previous.keySet())
            if (!java.util.Objects.equals(previous.get(key), next.get(key))) return false;
        return true;
    }
    void notice(String message) {
        main.post(() -> {
            if (stopped || !activity.hasWindowFocus()) return;
            long ticket = NativeBridge.queueGameNotice(message);
            if (ticket == 0) {
                showFallback(message);
                return;
            }
            // No ready game tick, or the managed string could not be created.
            main.postDelayed(() -> {
                if (NativeBridge.takeGameNoticeFallback(ticket) && !stopped && activity.hasWindowFocus())
                    showFallback(message);
            }, 1000);
        });
    }

    private void showFallback(String message) {
        android.widget.Toast.makeText(activity, message, android.widget.Toast.LENGTH_SHORT).show();
    }

    private final Runnable captureLoop = new Runnable() {
        public void run() {
            if (stopped)
                return;
            features.pointer.update(activity, main, features, keyboard, enabled, capture);
            main.postDelayed(this, 50);
        }
    };

    public static void onWindowFocus(Activity activity, boolean focused) {
        CaptureController c = current;
        if (c != null && c.activity == activity && !c.stopped)
            c.features.focus.update(focused, c.main, c.features, c.keyboard);
    }

    public static boolean onTouch(Activity activity, MotionEvent event) {
        CaptureController c = current;
        if (c == null || c.activity != activity || c.stopped)
            return false;
        c.keyboard.onTouch(event, c.main);
        return c.features.focus.onTouch(activity, event, c.enabled);
    }

    public static boolean onMotion(MotionEvent event) {
        CaptureController c = current;
        return c != null && !c.stopped && c.enabled && c.capture && c.features.pointer.motion(event, c.main);
    }

    public static boolean onKey(Activity activity, KeyEvent event) {
        CaptureController c = current;
        return c != null && c.activity == activity && !c.stopped
                && c.keyboard.onKey(event, c.enabled, c.capture, c.features);
    }
}
