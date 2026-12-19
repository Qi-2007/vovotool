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
    private Handler background;
    private volatile boolean stopped;
    private volatile boolean enabled = true, capture = true;
    private final FeatureRegistry features = new FeatureRegistry();
    private final KeyboardFeature keyboard;

    private CaptureController(Activity activity) {
        this.activity = activity;
        keyboard = new KeyboardFeature(activity);
        features.focus.start(activity);
        thread.start();
        background = new Handler(thread.getLooper());
        background.post(configLoop);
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
        main.removeCallbacksAndMessages(null);
        background.removeCallbacksAndMessages(null);
        keyboard.leftAlt.clear();
        features.pointer.stop();
        NativeBridge.setCaptureState(false, false);
        thread.quitSafely();
    }
    private final Runnable configLoop = new Runnable() {
        public void run() {
            if (stopped)
                return;
            try (Cursor c = activity.getContentResolver().query(Settings.URI, null, null, null, null)) {
                if (c == null || !c.moveToFirst())
                    throw new IllegalStateException("Module configuration provider unavailable");
                enabled = Feature.flag(c, "enabled");
                capture = Feature.flag(c, "capture");
                features.apply(activity, c);
                Bundle report = features.collect(c, CaptureController.this);
                activity.getContentResolver().call(Settings.URI, "report", null, report);
            } catch (Exception e) {
                main.post(() -> {
                    if (!stopped)
                        Settings.requestConfigurationWakeup(activity);
                });
                Log.w("vovotool", "Module configuration unavailable", e);
            }
            background.postDelayed(this, 1000);
        }
    };
    void notice(String message) {
        main.post(() -> {
            if (!stopped && activity.hasWindowFocus())
                android.widget.Toast.makeText(activity, message, android.widget.Toast.LENGTH_SHORT).show();
        });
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
