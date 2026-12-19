package com.qi.vovotool;

import android.app.Activity;
import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.os.Bundle;
import android.os.Handler;
import android.os.SystemClock;
import android.util.Log;
import android.view.InputDevice;
import android.view.MotionEvent;

final class FocusGuardFeature extends Feature {
    static final FeatureState FOCUS_STATE = new FeatureState("focusState", 9, NativeBridge::focusState);
    static final FeatureState WINDOW_STATE = new FeatureState("windowState", 10, null);
    FocusGuardFeature() {
        super(FOCUS_STATE, WINDOW_STATE);
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("focus_guard", p.getBoolean("focus_guard", true));
    }

    @Override
    void apply(Context context, Cursor c) {
        focusGuard = flag(c, "focus_guard");
        NativeBridge.configureFocusGuard(focusGuard);
    }

    @Override
    Bundle localCall(Context context, String method, String arg, Bundle extras) {
        if ("set_focus_guard".equals(method))
            return setFlag(context, "focus_guard", arg, false);
        return null;
    }

    private volatile boolean focusGuard = true;
    private volatile boolean windowFocused, focusTouchArmed, swallowTouch;
    private long focusGainedAt;
    private volatile int focusLosses, focusGains, swallowedGestures, swallowedEvents, touchDowns,
            lastTouchSource, lastTouchAction;

    void start(Activity activity) {
        windowFocused = activity.hasWindowFocus();
        focusTouchArmed = !windowFocused;
    }

    @Override
    void poll(Cursor c, Bundle report, CaptureController controller) {
        report.putIntArray("windowState",
                new int[] {focusLosses, focusGains, touchDowns, swallowedGestures, swallowedEvents,
                        windowFocused ? 1 : 0, swallowTouch ? 1 : 0, focusGuard ? 1 : 0, lastTouchSource,
                        lastTouchAction});
    }

    void update(boolean focused, Handler main, FeatureRegistry features, KeyboardFeature keyboard) {
        if (windowFocused == focused)
            return;
        windowFocused = focused;
        if (focused) {
            focusGains++;
            focusGainedAt = SystemClock.uptimeMillis();
            final long gained = focusGainedAt;
            main.postDelayed(() -> {
                if (windowFocused && focusGainedAt == gained && !swallowTouch)
                    focusTouchArmed = false;
            }, 180);
        } else {
            focusLosses++;
            focusTouchArmed = true;
            for (ShortcutFeature shortcut : features.shortcuts) shortcut.focusLost();
            keyboard.leftAlt.clear();
        }
        NativeBridge.setCaptureState(false, focused);
        Log.i("vovotool", "Game window focus=" + focused);
    }

    boolean onTouch(Activity activity, MotionEvent event, boolean enabled) {
        int action = event.getActionMasked();
        if (!event.isFromSource(InputDevice.SOURCE_TOUCHSCREEN))
            return false;
        lastTouchSource = event.getSource();
        lastTouchAction = action;
        if (action == MotionEvent.ACTION_DOWN) {
            touchDowns++;
            boolean refocus = focusTouchArmed
                    && (!windowFocused || !activity.hasWindowFocus()
                            || event.getDownTime() <= focusGainedAt + 180);
            if (focusGuard && enabled && refocus) {
                int[] state = NativeBridge.state();
                if (state[0] == 2 && state[1] == 2) {
                    swallowTouch = true;
                    swallowedGestures++;
                    Log.i("vovotool", "Touch gesture used only to refocus the PC game window");
                }
            }
            focusTouchArmed = false;
        }
        if (!swallowTouch) {
            NativeBridge.noteTouch(action);
            return false;
        }
        swallowedEvents++;
        if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL)
            swallowTouch = false;
        return true;
    }
}
