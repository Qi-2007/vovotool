package com.qi.vovotool;

import android.app.Activity;
import android.app.Application;
import android.content.Context;
import android.content.SharedPreferences;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import java.lang.reflect.Method;
import java.util.function.Function;

/** Install only in the game main process and the optional HyperOS scope. */
final class ModuleHooks {
    private static boolean registered;
    private static boolean installed;

    private ModuleHooks() {}

    static synchronized void load(HookBridge.Backend backend, String pkg, String process, ClassLoader loader,
            Function<String, SharedPreferences> preferences) {
        boolean powerKeeper = SystemFpsUnlock.OWNER.equals(pkg);
        if (registered || (!powerKeeper && (!Settings.isGame(pkg) || !pkg.equals(process)))) return;
        HookBridge.bind(backend);
        try {
            if (powerKeeper) {
                if (HyperOs.detected()) {
                    RemoteSettings.bind(Settings.GAME, preferences);
                    RemoteSettings.bind(Settings.GAME_OS, preferences);
                    SystemFpsUnlock.install(loader);
                }
                else HookBridge.log("vovotool: system frame rate hook skipped on non-HyperOS");
            } else {
                RemoteSettings.bind(pkg, preferences);
                HookBridge.hook(Application.class.getDeclaredMethod("attach", Context.class),
                        HookBridge.after(call -> {
                            if (!call.hasThrowable()) attach(pkg, (Context) call.args[0]);
                        }));
            }
            registered = true;
        } catch (Throwable error) {
            HookBridge.log(error);
        }
    }

    private static synchronized void attach(String pkg, Context context) {
        if (installed || !pkg.equals(context.getPackageName())) return;
        try {
            String version = context.getPackageManager().getPackageInfo(pkg, 0).versionName;
            NativeBridge.load(context);
            FeatureRegistry.loadInitial(context);
            installInput(context.getClassLoader());
            if (Settings.GAME.equals(pkg)) QrLoginBridge.install(context.getClassLoader());
            installed = true;
            HookBridge.log("vovotool: module loaded for " + version);
        } catch (Throwable error) {
            HookBridge.log(error);
        }
    }

    private static void installInput(ClassLoader loader) throws ReflectiveOperationException {
        Class<?> activity = Class.forName("com.miHoYo.GetMobileInfo.MainActivity", false, loader);
        HookBridge.hook(inheritedMethod(activity, "dispatchKeyEvent", KeyEvent.class), HookBridge.before(p -> {
            if (CaptureController.onKey((Activity) p.thisObject, (KeyEvent) p.args[0])) p.setResult(true);
        }));
        HookBridge.hook(inheritedMethod(activity, "dispatchTouchEvent", MotionEvent.class), HookBridge.before(p -> {
            if (CaptureController.onTouch((Activity) p.thisObject, (MotionEvent) p.args[0])) p.setResult(true);
        }));
        HookBridge.hook(inheritedMethod(activity, "onWindowFocusChanged", boolean.class),
                HookBridge.before(p -> CaptureController.onWindowFocus((Activity) p.thisObject, (Boolean) p.args[0])));
        HookBridge.hook(Activity.class.getDeclaredMethod("onResume"), HookBridge.after(p -> {
            Activity a = (Activity) p.thisObject;
            if (!p.hasThrowable() && Settings.isGame(a.getPackageName()) && a.getClass().getName().contains("MainActivity"))
                CaptureController.connect(a);
        }));
        HookBridge.hook(Activity.class.getDeclaredMethod("onDestroy"),
                HookBridge.after(p -> CaptureController.disconnect((Activity) p.thisObject)));
        HookBridge.Callback motion = HookBridge.before(p -> {
            if (CaptureController.onMotion((MotionEvent) p.args[0])) p.setResult(true);
        });
        HookBridge.hook(ViewGroup.class.getDeclaredMethod("dispatchCapturedPointerEvent", MotionEvent.class), motion);
        HookBridge.hook(View.class.getDeclaredMethod("dispatchCapturedPointerEvent", MotionEvent.class), motion);
    }

    private static Method inheritedMethod(Class<?> owner, String name, Class<?>... types) throws NoSuchMethodException {
        for (Class<?> c = owner; c != null; c = c.getSuperclass()) {
            try {
                return c.getDeclaredMethod(name, types);
            } catch (NoSuchMethodException ignored) {
                // Some builds inherit the callback from a base activity.
            }
        }
        throw new NoSuchMethodException(name);
    }
}
