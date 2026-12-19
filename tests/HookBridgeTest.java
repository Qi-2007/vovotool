package com.qi.vovotool;

import java.lang.reflect.Method;
import java.util.ArrayList;
import java.util.List;

/** Exercise the shared callback contract on the host, without Android or a framework. */
public final class HookBridgeTest {
    static int sample(int n) { return n; }
    static void sample() {}

    private static HookBridge.Call call(int n) throws NoSuchMethodException {
        return new HookBridge.Call(HookBridgeTest.class.getDeclaredMethod("sample", int.class), null,
                new Object[]{n});
    }

    public static void main(String[] args) throws Throwable {
        List<Method> registered = new ArrayList<>();
        List<Throwable> errors = new ArrayList<>();
        HookBridge.bind(new HookBridge.Backend() {
            public void register(Method m, HookBridge.Callback callback) { registered.add(m); }
            public void writeLog(String message, Throwable failure) { errors.add(failure); }
        });
        HookBridge.hookAllMethods(HookBridgeTest.class, "sample", new HookBridge.Callback());
        assert registered.size() == 2;

        List<Object> sequence = new ArrayList<>();
        HookBridge.Callback change = new HookBridge.Callback() {
            @Override void before(HookBridge.Call c) {
                c.extra = c.args[0];
                c.args[0] = (Integer)c.extra + 10;
            }
            @Override void after(HookBridge.Call c) {
                sequence.add(c.extra);
                sequence.add(c.hasThrowable());
            }
        };
        Object result = HookBridge.intercept(change, call(1), outer -> {
            assert outer[0].equals(11);
            return HookBridge.intercept(change, call(2), inner -> inner[0]);
        });
        assert result.equals(12);
        assert sequence.equals(java.util.Arrays.asList(2, false, 1, false));

        int[] calls = {0};
        HookBridge.Proceed count = values -> ++calls[0];
        Object consumed = HookBridge.intercept(HookBridge.before(c -> c.setResult(true)), call(0), count);
        Object empty = HookBridge.intercept(HookBridge.before(c -> c.setResult(null)), call(0), count);
        assert Boolean.TRUE.equals(consumed) && empty == null && calls[0] == 0;
        Throwable failure = new IllegalStateException();
        try {
            HookBridge.intercept(HookBridge.before(c -> c.setThrowable(failure)), call(0), count);
            throw new AssertionError("deliberate exception was lost");
        } catch (IllegalStateException e) { assert e == failure && calls[0] == 0; }
        try {
            HookBridge.intercept(change, call(3), values -> { throw failure; });
            throw new AssertionError("original exception was lost");
        } catch (IllegalStateException e) {
            assert e == failure && sequence.subList(4, 6).equals(java.util.Arrays.asList(3, true));
        }

        HookBridge.Callback broken = new HookBridge.Callback() {
            @Override void before(HookBridge.Call c) { c.setResult(null); throw new RuntimeException(); }
            @Override void after(HookBridge.Call c) { c.setResult(null); throw new RuntimeException(); }
        };
        Object original = HookBridge.intercept(broken, call(0), count);
        assert original.equals(1) && calls[0] == 1 && errors.size() == 2;
        System.out.println("PASS: hook arguments, nested calls, early results, cleanup and exceptions");
    }
}
