package com.qi.vovotool;

import io.github.libxposed.api.XposedInterface;
import io.github.libxposed.api.XposedInterface.Chain;
import io.github.libxposed.api.XposedInterface.ExceptionMode;
import io.github.libxposed.api.XposedInterface.HookBuilder;
import io.github.libxposed.api.XposedInterface.Hooker;
import io.github.libxposed.api.XposedInterfaceWrapper;
import io.github.libxposed.api.XposedModuleInterface;
import java.lang.reflect.InvocationHandler;
import java.lang.reflect.Method;
import java.lang.reflect.Proxy;
import java.util.Collections;
import java.util.concurrent.atomic.AtomicReference;

/** Host-only framework simulation. This class and the API jar stay out of the APK. */
public final class ModernEntryTest {
    private static <T> T fake(Class<T> type, InvocationHandler call) {
        return type.cast(Proxy.newProxyInstance(type.getClassLoader(), new Class<?>[]{type}, call));
    }

    private static int sample(int value) { return value; }

    public static void main(String[] args) throws Throwable {
        XposedEntry entry = new XposedEntry();
        AtomicReference<Hooker> installed = new AtomicReference<>();
        Method sample = ModernEntryTest.class.getDeclaredMethod("sample", int.class);
        HookBuilder builder = fake(HookBuilder.class, (proxy, method, values) -> {
            if (method.getName().equals("setExceptionMode")) {
                assert values[0] == ExceptionMode.PASSTHROUGH;
                return proxy;
            }
            if (method.getName().equals("intercept")) {
                installed.set((Hooker)values[0]);
                return null;
            }
            throw new AssertionError(method);
        });
        XposedInterface framework = fake(XposedInterface.class, (proxy, method, values) -> {
            if (method.getName().equals("hook") && values[0] == sample) return builder;
            throw new AssertionError(method);
        });
        // Only a framework attaches an entry. API 102 added a second framework-side argument.
        for (Method m : XposedInterfaceWrapper.class.getMethods()) {
            if (!m.getName().equals("attachFramework")) continue;
            if (m.getParameterCount() == 1) m.invoke(entry, framework);
            else m.invoke(entry, framework, (Runnable)() -> {});
        }
        entry.onModuleLoaded(fake(XposedModuleInterface.ModuleLoadedParam.class, (p, m, a) -> "test.app"));
        entry.onPackageReady(fake(XposedModuleInterface.PackageReadyParam.class, (p, m, a) -> {
            if (m.getName().equals("isFirstPackage")) return false;
            throw new AssertionError("Unexpected secondary package access: " + m);
        }));

        int[] calls = {0};
        Chain chain = fake(Chain.class, (proxy, method, values) -> {
            switch (method.getName()) {
                case "getThisObject": return null;
                case "getArgs": return Collections.singletonList(5);
                case "proceed":
                    calls[0]++;
                    return sample((Integer)((Object[])values[0])[0]);
                default: throw new AssertionError(method);
            }
        });
        HookBridge.bind(entry);
        HookBridge.hook(sample, HookBridge.before(c -> c.args[0] = 17));
        Object result = installed.get().intercept(chain);
        assert result.equals(17) && calls[0] == 1;
        HookBridge.hook(sample, HookBridge.before(c -> c.setResult(0)));
        result = installed.get().intercept(chain);
        assert result.equals(0) && calls[0] == 1;
        System.out.println("PASS: modern entry, simulated interceptor chain and secondary package");
    }
}
