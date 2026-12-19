package com.qi.vovotool;

import java.lang.reflect.Method;
import java.util.function.Consumer;

/** The settings process must be able to load feature classes without either framework API. */
final class HookBridge {
    interface Backend {
        void register(Method method, Callback callback);
        void writeLog(String message, Throwable error);
    }

    interface Proceed {
        Object invoke(Object[] args) throws Throwable;
    }

    static class Callback {
        void before(Call call) {}
        void after(Call call) {}
    }

    /** Owned by one invocation, including nested calls to the same method. */
    static final class Call {
        final Method method;
        final Object thisObject;
        final Object[] args;
        Object extra;
        boolean handled;
        Object result;
        Throwable error;

        Call(Method method, Object receiver, Object[] args) {
            this.method = method;
            thisObject = receiver;
            this.args = args;
        }

        boolean hasThrowable() { return error != null; }

        void setResult(Object value) {
            handled = true;
            result = value;
            error = null;
        }

        void setThrowable(Throwable throwable) {
            handled = true;
            result = null;
            error = throwable;
        }
    }

    private static volatile Backend backend;
    private HookBridge() {}

    static void bind(Backend instance) {
        backend = instance;
    }

    static void log(String message) { backend.writeLog(message, null); }
    static void log(Throwable error) { backend.writeLog("Module callback failed", error); }

    static void hook(Method method, Callback callback) {
        backend.register(method, callback);
    }

    static void hookAllMethods(Class<?> owner, String name, Callback callback) {
        for (Method method : owner.getDeclaredMethods()) {
            if (method.getName().equals(name)) hook(method, callback);
        }
    }

    static Callback before(Consumer<Call> action) {
        return new Callback() {
            @Override void before(Call call) { action.accept(call); }
        };
    }

    static Callback after(Consumer<Call> action) {
        return new Callback() {
            @Override void after(Call call) { action.accept(call); }
        };
    }

    static void enter(Callback callback, Call call) {
        try {
            callback.before(call);
        } catch (Throwable error) {
            // A broken observer must not accidentally consume the original call.
            call.handled = false;
            call.error = null;
            call.result = null;
            log(error);
        }
    }

    static void exit(Callback callback, Call call) {
        boolean handled = call.handled;
        Object result = call.result;
        Throwable failure = call.error;
        try {
            callback.after(call);
        } catch (Throwable error) {
            call.handled = handled;
            call.result = result;
            call.error = failure;
            log(error);
        }
    }

    static Object intercept(Callback callback, Call call, Proceed next) throws Throwable {
        enter(callback, call);
        if (!call.handled) {
            try {
                call.result = next.invoke(call.args);
            } catch (Throwable error) {
                call.error = error;
            }
        }
        // Cleanup must also run when the intercepted method threw.
        exit(callback, call);
        if (call.error != null) throw call.error;
        return call.result;
    }
}
