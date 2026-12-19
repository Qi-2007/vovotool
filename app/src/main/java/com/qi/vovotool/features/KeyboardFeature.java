package com.qi.vovotool;

import android.app.Activity;
import android.graphics.Rect;
import android.os.Handler;
import android.util.Log;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.SurfaceView;
import android.view.View;

final class KeyboardFeature {
    private final Activity activity;
    KeyboardFeature(Activity activity) {
        this.activity = activity;
    }
    // 对齐上游 62163c49：复合键盘在 Pointer Capture 重置时会收到系统合成的取消 UP，
    // 暂扣到真实物理松手再放行，避免游戏提前退出 Alt 光标状态。
    final LeftAltHold<KeyEvent> leftAlt = new LeftAltHold<>(this::dispatchAbandonedAltUp);
    private volatile boolean imeVisible; // 软键盘弹出（聊天输入框激活）
    private volatile boolean chatOpen; // 聊天框打开（回车触发的显式状态）
    private boolean chatFocusLeft; // 聊天期间焦点是否曾离开游戏画面

    boolean editing(View view) {
        // 软键盘是否弹出：可见显示区域高度明显小于窗口高度即认为输入法占据屏幕。
        boolean ime = false;
        try {
            Rect r = new Rect();
            View root = activity.getWindow().getDecorView();
            root.getWindowVisibleDisplayFrame(r);
            int screenH = root.getHeight();
            ime = screenH > 0 && (screenH - r.bottom) > screenH / 5;
        } catch (Throwable ignored) {
        }
        imeVisible = ime;
        // 两段式焦点检测关聊天框：必须先看焦点离开游戏画面(聊天 UI 出现)，
        // 再看焦点回到 SurfaceView(聊天框关闭)，才恢复独占。
        // 避免刚打开时焦点还在 SurfaceView 就误判关闭。
        if (chatOpen) {
            if (view != null && !(view instanceof SurfaceView))
                chatFocusLeft = true;
            else if (chatFocusLeft && view instanceof SurfaceView) {
                chatOpen = false;
                chatFocusLeft = false;
                Log.i("vovotool", "Chat closed by focus return");
            }
        }
        return imeVisible || chatOpen;
    }

    void onTouch(MotionEvent event, Handler main) {
        int action = event.getActionMasked();
        // 聊天框打开时任意点击(鼠标/触摸)界面外 → 延迟检查软键盘未弹、焦点不在输入框 → 恢复独占。
        // 必须放在 SOURCE_TOUCHSCREEN 过滤之前：鼠标点击(source=0x2002)走这里，不是触摸。
        if (chatOpen && action == MotionEvent.ACTION_UP) {
            main.postDelayed(() -> {
                if (!chatOpen)
                    return;
                View f = activity.getWindow().getDecorView().findFocus();
                boolean editing = f != null && f.onCheckIsTextEditor();
                if (!imeVisible && !editing) {
                    chatOpen = false;
                    chatFocusLeft = false;
                    Log.i("vovotool", "Chat closed by outside click");
                }
            }, 500);
        }
    }

    private void dispatchAbandonedAltUp(KeyEvent event) {
        try {
            Log.i("vovotool",
                    "Alt diagnostic replayCanceledUp device=" + event.getDeviceId()
                            + " downTime=" + event.getDownTime());
            activity.dispatchKeyEvent(event);
        } catch (RuntimeException e) {
            Log.w("vovotool", "Alt diagnostic replay failed: " + e.getClass().getSimpleName());
        }
    }
    private boolean noteAlt(KeyEvent event, boolean track) {
        int action = event.getAction(), deviceId = event.getDeviceId();
        boolean captureCancel = false;
        if (event.getKeyCode() == KeyEvent.KEYCODE_ALT_LEFT) {
            if (action == KeyEvent.ACTION_UP) {
                // 真实 UP 结束 hold 并覆盖暂扣事件；仅匹配的合成取消 UP 被暂扣。
                captureCancel = leftAlt.up(deviceId, event.getDownTime(), event.getEventTime(),
                        track && event.isCanceled(), () -> new KeyEvent(event));
            } else if (track) {
                InputDevice device = event.getDevice();
                boolean hasPointer = device != null
                        && (device.supportsSource(InputDevice.SOURCE_MOUSE)
                                || device.supportsSource(InputDevice.SOURCE_MOUSE_RELATIVE)
                                || device.supportsSource(InputDevice.SOURCE_TOUCHPAD));
                leftAlt.down(deviceId, event.getDownTime(), hasPointer);
            }
        }
        if (action == KeyEvent.ACTION_UP || event.getRepeatCount() == 0)
            Log.i("vovotool",
                    "Alt diagnostic action=" + action + " key=" + event.getKeyCode() + " scan="
                            + event.getScanCode() + " source=0x" + Integer.toHexString(event.getSource())
                            + " device=" + deviceId + " meta=0x" + Integer.toHexString(event.getMetaState())
                            + " flags=0x" + Integer.toHexString(event.getFlags()) + " downTime="
                            + event.getDownTime() + " eventTime=" + event.getEventTime() + " tracking=" + track
                            + " captureCancel=" + captureCancel + " leftAltHeld=" + leftAlt.isHeld());
        return captureCancel;
    }

    boolean onKey(KeyEvent event, boolean enabled, boolean capture, FeatureRegistry features) {
        int action = event.getAction();
        if (action != KeyEvent.ACTION_DOWN && action != KeyEvent.ACTION_UP)
            return false;
        int code = event.getKeyCode();
        boolean active = enabled && activity.hasWindowFocus();
        // 对齐上游：Alt 事件始终交给左 Alt 跟踪器，合成取消 UP 暂扣到物理松手。
        if (code == KeyEvent.KEYCODE_ALT_LEFT)
            return noteAlt(event, active && capture);
        if (code == KeyEvent.KEYCODE_ALT_RIGHT)
            noteAlt(event, false);
        if (!active)
            return false;
        // 回车：大世界按下即视为打开聊天框，释放光标（游戏照常处理，不消费）。
        if (action == KeyEvent.ACTION_DOWN
                && (code == KeyEvent.KEYCODE_ENTER || code == KeyEvent.KEYCODE_NUMPAD_ENTER) && !chatOpen) {
            int[] st = NativeBridge.state();
            if (st[0] == 2 && st[1] == 2 && st[2] == -1) {
                chatOpen = true;
                chatFocusLeft = false;
                Log.i("vovotool", "Chat opened by Enter");
            }
        }
        // ESC：关闭聊天框，恢复独占。
        if (action == KeyEvent.ACTION_DOWN && code == KeyEvent.KEYCODE_ESCAPE && chatOpen) {
            chatOpen = false;
            chatFocusLeft = false;
            Log.i("vovotool", "Chat closed by Esc");
        }
        // Some keyboard layouts label the physical Esc key as Android Back.
        if (code == KeyEvent.KEYCODE_BACK && event.isFromSource(InputDevice.SOURCE_KEYBOARD)
                && event.getScanCode() == 1)
            code = KeyEvent.KEYCODE_ESCAPE;
        for (ShortcutFeature shortcut : features.shortcuts)
            if (shortcut.consumeHeld(action, code))
                return true;
        View focus = activity.getCurrentFocus();
        if (focus != null && focus.onCheckIsTextEditor())
            return false;
        if (action == KeyEvent.ACTION_DOWN) {
            for (ShortcutFeature shortcut : features.shortcuts)
                if (shortcut.press(code, event))
                    return true;
        }
        if (code != KeyEvent.KEYCODE_ENTER && code != KeyEvent.KEYCODE_NUMPAD_ENTER
                && code != KeyEvent.KEYCODE_ESCAPE)
            return false;
        boolean handled = NativeBridge.key(code, action == KeyEvent.ACTION_DOWN);
        if (handled && event.getRepeatCount() == 0)
            Log.i("vovotool",
                    "Keyboard bridge code=" + code + " action=" + action + " scan=" + event.getScanCode());
        return handled;
    }
}
