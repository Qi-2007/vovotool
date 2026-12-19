package com.qi.vovotool;

import android.util.Log;
import io.github.libxposed.api.XposedInterface;
import io.github.libxposed.api.XposedModule;
import java.lang.reflect.Method;

/** API 101 lifecycle and interception contract, built against libxposed 102. */
public final class XposedEntry extends XposedModule implements HookBridge.Backend {
    private String processName;

    @Override public void onModuleLoaded(ModuleLoadedParam param) {
        processName = param.getProcessName();
    }

    @Override public void onPackageReady(PackageReadyParam param) {
        if (!param.isFirstPackage()) return;
        ModuleHooks.load(this, param.getPackageName(), processName, param.getClassLoader(), group -> {
            if ((getFrameworkProperties() & XposedInterface.PROP_CAP_REMOTE) == 0)
                throw new UnsupportedOperationException("Framework lacks remote preferences");
            return getRemotePreferences(group);
        });
    }

    @Override public void register(Method method, HookBridge.Callback callback) {
        // The bridge handles observer errors. Propagate deliberate short-circuit errors
        // without the framework retrying the original method.
        hook(method).setExceptionMode(XposedInterface.ExceptionMode.PASSTHROUGH).intercept(chain -> {
            HookBridge.Call call = new HookBridge.Call(method, chain.getThisObject(), chain.getArgs().toArray());
            return HookBridge.intercept(callback, call, chain::proceed);
        });
    }

    @Override public void writeLog(String message, Throwable error) {
        if (error == null) log(Log.INFO, "vovotool", message);
        else log(Log.ERROR, "vovotool", message, error);
    }
}
