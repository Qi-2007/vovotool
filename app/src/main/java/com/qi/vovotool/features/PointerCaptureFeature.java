package com.qi.vovotool;

import android.app.Activity;
import android.content.SharedPreferences;
import android.os.Handler;
import android.os.SystemClock;
import android.util.Log;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.widget.LinearLayout;

final class PointerCaptureFeature extends Feature {
    @Override
    void build(FeatureUi ui) {
        LinearLayout layout = ui.card(ui.controls);
        ui.toggle(layout, "启用自动捕获指针", "capture", true);
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("capture", p.getBoolean("capture", true));
    }

    private View view;
    private int lastCaptureDiagnostic = -1;
    private int lastCaptureCursor = Integer.MIN_VALUE;
    private long fingerDown;
    private float fingerTravel;
    private boolean tapping;

    void stop() {
        if (view != null && view.hasPointerCapture())
            view.releasePointerCapture();
    }

    private void releaseCapture(
            View target, boolean focused, boolean enabled, boolean capture, LeftAltHold<KeyEvent> leftAlt) {
        if (focused && enabled && capture && leftAlt.isHeld())
            leftAlt.releasingCapture(SystemClock.uptimeMillis());
        Log.i("vovotool", "Capture diagnostic releasePointerCapture");
        target.releasePointerCapture();
    }

    void update(Activity activity, Handler main, FeatureRegistry features, KeyboardFeature keyboard,
            boolean enabled, boolean capture) {
        LeftAltHold<KeyEvent> leftAlt = keyboard.leftAlt;
        try {
            View focused = activity.getWindow().getDecorView().findFocus();
            if (focused != null && focused != view) {
                if (view != null && view.hasPointerCapture())
                    releaseCapture(view, activity.hasWindowFocus(), enabled, capture, leftAlt);
                view = focused;
            }
            int[] state = NativeBridge.state();
            boolean focus = view != null && view.isAttachedToWindow() && view.hasWindowFocus()
                    && !activity.isFinishing();
            features.focus.update(focus, main, features, keyboard);
            if (!focus || !enabled || !capture)
                leftAlt.clear();
            else if (leftAlt.isHeld())
                leftAlt.removeMissingDevices(id -> id < 0 || InputDevice.getDevice(id) != null);
            boolean altHeld = leftAlt.isHeld();
            boolean editing = keyboard.editing(view);
            boolean desired = enabled && capture && state[0] == 2 && state[1] == 2 && state[2] == -1 && focus
                    && !altHeld && !editing;
            boolean before = view != null && view.hasPointerCapture();
            int captureState = (desired ? 1 : 0) | (before ? 2 : 0) | (altHeld ? 4 : 0);
            if (captureState != lastCaptureDiagnostic || (altHeld && state[2] != lastCaptureCursor)) {
                lastCaptureDiagnostic = captureState;
                lastCaptureCursor = state[2];
                Log.i("vovotool",
                        "Capture diagnostic desired=" + desired + " actual=" + before + " stage=" + state[0]
                                + " mode=" + state[1] + " cursor=" + state[2] + " focus=" + focus
                                + " leftAltHeld=" + altHeld);
            }
            if (view != null) {
                if (desired && !before) {
                    Log.i("vovotool", "Capture diagnostic requestPointerCapture");
                    view.requestPointerCapture();
                } else if (!desired && before)
                    releaseCapture(view, focus, enabled, capture, leftAlt);
            }
            boolean actual = view != null && view.hasPointerCapture();
            NativeBridge.setCaptureState(actual, focus);
        } catch (Exception e) {
            Log.w("vovotool", "Pointer capture update failed: " + e.getClass().getSimpleName());
        }
    }

    boolean motion(MotionEvent event, Handler main) {
        if (view == null || !view.hasPointerCapture())
            return false;
        int source = event.getSource();
        boolean pad = (source & 0x100008) == 0x100008;
        if (!pad && (source & 0x20004) != 0x20004)
            return false;
        int[] state = NativeBridge.state();
        if (state[0] != 2 || state[2] != -1)
            return false;
        int action = event.getActionMasked(), count = event.getPointerCount();
        float x = 0, y = 0, vertical = 0, horizontal = 0;
        if (action == MotionEvent.ACTION_MOVE || action == MotionEvent.ACTION_HOVER_MOVE) {
            int history = event.getHistorySize();
            if (pad) {
                for (int n = 0; n < history; n++) {
                    x += event.getHistoricalAxisValue(27, 0, n);
                    y += event.getHistoricalAxisValue(28, 0, n);
                }
                x += event.getAxisValue(27, 0);
                y += event.getAxisValue(28, 0);
            } else {
                for (int n = 0; n < history; n++) {
                    x += event.getHistoricalX(0, n);
                    y += event.getHistoricalY(0, n);
                }
                x += event.getX(0);
                y += event.getY(0);
            }
            fingerTravel += Math.abs(x) + Math.abs(y);
            if (count != 1)
                x = y = 0;
        }
        if (action == MotionEvent.ACTION_SCROLL) {
            vertical = event.getAxisValue(9);
            horizontal = event.getAxisValue(10);
        }
        int buttons = event.getButtonState();
        if (pad && action == MotionEvent.ACTION_DOWN) {
            fingerDown = event.getEventTime();
            fingerTravel = 0;
        }
        if (pad && action == MotionEvent.ACTION_UP && event.getEventTime() - fingerDown < 200
                && fingerTravel < 6) {
            buttons |= 1;
            tapping = true;
            main.postDelayed(() -> {
                tapping = false;
                NativeBridge.motion(0, 0, 0, 0, 0);
            }, 70);
        }
        if (tapping)
            buttons |= 1;
        NativeBridge.motion(x, -y, vertical, horizontal, buttons);
        return true;
    }
}
