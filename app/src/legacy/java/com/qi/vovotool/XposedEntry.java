package com.qi.vovotool;

import de.robv.android.xposed.IXposedHookLoadPackage;
import de.robv.android.xposed.XC_MethodHook;
import de.robv.android.xposed.XposedBridge;
import de.robv.android.xposed.callbacks.XC_LoadPackage;
import java.lang.reflect.Method;
import java.util.concurrent.atomic.AtomicInteger;

/** Only compiled for the legacy APK. */
public final class XposedEntry implements IXposedHookLoadPackage, HookBridge.Backend {
    private static final AtomicInteger IDS = new AtomicInteger();

    @Override public void handleLoadPackage(XC_LoadPackage.LoadPackageParam param) {
        ModuleHooks.load(this, param.packageName, param.processName, param.classLoader);
    }

    @Override public void register(Method method, HookBridge.Callback callback) {
        String key = "com.qi.vovotool.hook." + IDS.incrementAndGet();
        XposedBridge.hookMethod(method, new XC_MethodHook() {
            @Override protected void beforeHookedMethod(MethodHookParam param) {
                HookBridge.Call call = new HookBridge.Call(method, param.thisObject, param.args);
                param.setObjectExtra(key, call);
                HookBridge.enter(callback, call);
                if (call.error != null) param.setThrowable(call.error);
                else if (call.handled) param.setResult(call.result);
            }

            @Override protected void afterHookedMethod(MethodHookParam param) {
                HookBridge.Call call = (HookBridge.Call) param.getObjectExtra(key);
                if (call == null) return;
                call.handled = false;
                call.error = param.getThrowable();
                call.result = param.getResult();
                HookBridge.exit(callback, call);
                if (call.handled) {
                    if (call.error != null) param.setThrowable(call.error);
                    else param.setResult(call.result);
                }
            }
        });
    }

    @Override public void writeLog(String message, Throwable error) {
        XposedBridge.log(message);
        if (error != null) XposedBridge.log(error);
    }
}
