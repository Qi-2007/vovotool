package com.qi.vovotool;

import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.SystemClock;

/**
 * Runs inside com.miui.powerkeeper. HyperOS applies a per-game refresh rate policy
 * (DisplayFrameSetting) which pins Genshin to 60 Hz even when the game itself is
 * unlocked. The selected graphics frame limit is mirrored onto that policy so the
 * display/compositor stops capping the game.
 */
final class SystemFpsUnlock {
    static final String OWNER = "com.miui.powerkeeper";
    private static final String CONFIG = "content://com.qi.vovotool.config/" + ConfigProvider.SYSTEM_FPS_PATH;
    private static final String DISPLAY_FRAME_SETTING = "com.miui.powerkeeper.statemachine.DisplayFrameSetting";
    private static final long CACHE_MS = 3000;
    private static final long REPORT_MS = 5000;
    private static long lastRead;
    private static volatile int cachedTarget;
    private static int lastApplied = -1;
    private static int lastRequested;
    private static boolean errorLogged;
    private static volatile int installed;
    private static volatile int errorCount;
    private static int[] lastReported = new int[0];
    private static long lastReport;

    private SystemFpsUnlock() {}

    static void install(ClassLoader loader) {
        try {
            HookBridge.hook(ModuleReflection.findClass(DISPLAY_FRAME_SETTING, loader)
                    .getDeclaredMethod("setScreenEffect", String.class, int.class, int.class), new HookBridge.Callback() {
                        @Override void before(HookBridge.Call param) {
                            try {
                                Object value = param.args[0];
                                if (!(value instanceof String) || !isGame((String) value)) return;
                                int target = target((String) value);
                                if (target <= SystemFpsPolicy.MINIMUM) return;
                                int requested = ((Integer) param.args[1]).intValue();
                                int userFps = ModuleReflection.getIntField(param.thisObject, "mUserFps");
                                param.extra = userFps;
                                param.args[1] = Integer.valueOf(target);
                                // The native clamp inside setScreenEffect rewrites fps to mUserFps
                                // unless mUserFps itself is the requested value.
                                ModuleReflection.setIntField(param.thisObject, "mUserFps", target);
                                note((String) value, requested, target);
                            } catch (Throwable error) {
                                fail(error);
                            }
                        }

                        @Override void after(HookBridge.Call param) {
                            Object saved = param.extra;
                            if (!(saved instanceof Integer)) return;
                            try {
                                ModuleReflection.setIntField(param.thisObject, "mUserFps", ((Integer) saved).intValue());
                            } catch (Throwable ignored) {
                            }
                        }
                    });
            installed = 1;
            HookBridge.log("vovotool: system frame rate hook installed");
        } catch (Throwable error) {
            fail(error);
            HookBridge.log("vovotool: system frame rate hook unavailable");
        }

        try {
            HookBridge.hook(ModuleReflection.findClass(DISPLAY_FRAME_SETTING, loader)
                    .getDeclaredMethod("applyFpsViaPowerkeeper", int.class), new HookBridge.Callback() {
                        @Override void before(HookBridge.Call param) {
                            try {
                                Object value = ModuleReflection.getObjectField(param.thisObject, "mCurrentFgPkg");
                                if (!(value instanceof String) || !isGame((String) value)) return;
                                int target = target((String) value);
                                if (target <= SystemFpsPolicy.MINIMUM) return;
                                int requested = ((Integer) param.args[0]).intValue();
                                if (requested < target) {
                                    param.args[0] = Integer.valueOf(target);
                                    note((String) value, requested, target);
                                }
                            } catch (Throwable error) {
                                fail(error);
                            }
                        }
                    });
            installed = 1;
        } catch (Throwable error) {
            fail(error);
            HookBridge.log("vovotool: powerkeeper fps fallback unavailable");
        }

        if (installed != 1) installed = -1;
        report(cachedTarget);
    }

    private static boolean isGame(String pkg) {
        return Settings.isGame(pkg);
    }

    /** 0 means "leave the system policy alone"; otherwise a display rate above 60. */
    private static String cachedGame;
    private static synchronized int target(String game) {
        if(!game.equals(cachedGame)){
            cachedGame=game;
            lastRead=0;
            lastApplied=-1;
            lastRequested=0;
            lastReported=new int[0];
        }
        long now = SystemClock.elapsedRealtime();
        if (lastRead != 0 && now - lastRead < CACHE_MS) return cachedTarget;
        lastRead = now;
        int result = 0;
        Context context = context();
        if (context != null) {
            Cursor cursor = null;
            try {
                cursor = context.getContentResolver().query(Uri.parse(CONFIG).buildUpon().appendQueryParameter("game",game).build(), null, null, null, null);
                if (cursor != null && cursor.moveToFirst()) {
                    int active = cursor.getInt(cursor.getColumnIndexOrThrow("active"));
                    int fps = cursor.getInt(cursor.getColumnIndexOrThrow("target_fps"));
                    if (active != 0) {
                        result = SystemFpsPolicy.resolve(fps, HyperOs.panelMaxHz(context));
                    }
                    errorLogged = false;
                }
            } catch (Throwable error) {
                // The provider may not be reachable yet (module app starting); retry on the next call.
                if (!errorLogged) {
                    errorLogged = true;
                    HookBridge.log("vovotool: system fps configuration unavailable");
                    HookBridge.log(error);
                }
            } finally {
                if (cursor != null) try { cursor.close(); } catch (Throwable ignored) {}
            }
        }
        cachedTarget = result;
        report(result);
        return result;
    }

    private static Context context() {
        try {
            Class<?> thread = Class.forName("android.app.ActivityThread");
            Object application = thread.getMethod("currentApplication").invoke(null);
            return application instanceof Context ? (Context) application : null;
        } catch (Throwable error) {
            return null;
        }
    }

    private static void note(String pkg, int requested, int target) {
        if (requested == lastApplied) return;
        lastApplied = requested;
        lastRequested = requested;
        HookBridge.log("vovotool: " + pkg + " system frame rate " + requested + " -> " + target);
        report(target);
    }

    private static void fail(Throwable error) {
        errorCount++;
        HookBridge.log(error);
        report(cachedTarget);
    }

    /** Published to the module UI as {installed, applied, lastRequested, errors}. */
    private static void report(int applied) {
        Context context = context();
        if (context == null) return;
        int[] state = {installed, applied, lastRequested, errorCount};
        long now = SystemClock.elapsedRealtime();
        if (now - lastReport < REPORT_MS && java.util.Arrays.equals(state, lastReported)) return;
        lastReported = state;
        lastReport = now;
        try {
            Bundle extras = new Bundle();
            extras.putIntArray("systemFpsState", state);
            context.getContentResolver().call(Uri.parse(CONFIG), "report_system_fps", cachedGame, extras);
        } catch (Throwable ignored) {
        }
    }
}
