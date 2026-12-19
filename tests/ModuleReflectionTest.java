package com.qi.vovotool;

import static com.qi.vovotool.ModuleReflection.*;

import java.io.IOException;

public final class ModuleReflectionTest {
    private static boolean initialized;

    private interface Named {
        default String name() { return "default"; }
    }

    private static class Parent {
        private int count = 2;
        private static final String KIND = "sample";
        private static String route(Object s) { return "static"; }
        private String route(String s) { return "instance"; }
        private String inherited(CharSequence s) { return "parent"; }
        private String shadow(Object s) { return "ancestor"; }
    }

    private static final class Child extends Parent implements Named {
        static { initialized = true; }
        private final String selected;

        private Child(Object value) { selected = "object"; }
        private Child(String value) { selected = "string"; }
        private String inherited(Object value) { return "child"; }
        private String shadow(Object value) { return "derived"; }
        private int increment(int value) { return value + 1; }
        private boolean flag(boolean value) { return !value; }
        private String choose(Integer value) { return "wrapper"; }
        private String choose(int value) { return "primitive"; }
        private String ambiguous(CharSequence value) { return "chars"; }
        private String ambiguous(Comparable<?> value) { return "comparable"; }
        private String exact(CharSequence value) { return "chars"; }
        private String exact(Comparable<?> value) { return "comparable"; }
        private String exact(String value) { return "exact"; }
        private void fail() { throw new UnsupportedOperationException(); }
        private void checked() throws IOException { throw new IOException(); }
    }

    private static void check(boolean ok) {
        if (!ok) throw new AssertionError();
    }

    private static void rejects(Runnable action, String expected) {
        try {
            action.run();
            throw new AssertionError("Expected " + expected);
        } catch (IllegalArgumentException e) {
            check(e.getMessage().contains(expected));
        }
    }

    public static void main(String[] args) {
        ClassLoader loader = ModuleReflectionTest.class.getClassLoader();
        Class<?> type = findClass(Child.class.getName(), loader);
        check(type == Child.class && !initialized);
        rejects(() -> findClass("missing.Example", loader), "Class not found");
        Object child = newInstance(type, (Object) null);
        check(initialized && "string".equals(getObjectField(child, "selected")));
        check("object".equals(getObjectField(newInstance(type, 9), "selected")));
        check("sample".equals(getStaticObjectField(type, "KIND")));
        check(getIntField(child, "count") == 2);
        setIntField(child, "count", 7);
        check(getIntField(child, "count") == 7);
        check("default".equals(callMethod(child, "name")));
        check("static".equals(callStaticMethod(type, "route", "value")));
        check("instance".equals(callMethod(child, "route", "value")));
        check("parent".equals(callMethod(child, "inherited", "value")));
        check("derived".equals(callMethod(child, "shadow", "value")));
        check("exact".equals(callMethod(child, "exact", "value")));
        check("wrapper".equals(callMethod(child, "choose", 12)));
        check(Integer.valueOf(6).equals(callMethod(child, "increment", 5)));
        check(Boolean.FALSE.equals(callMethod(child, "flag", true)));
        rejects(() -> callMethod(child, "ambiguous", "value"), "Ambiguous");
        rejects(() -> callMethod(child, "ambiguous", (Object) null), "Ambiguous");
        rejects(() -> callMethod(child, "increment", (Object) null), "No matching");
        rejects(() -> callMethod(child, "missing"), "No matching");
        rejects(() -> callStaticMethod(type, "name"), "No matching");
        rejects(() -> callMethod(child, "route", new Object()), "No matching");
        rejects(() -> getObjectField(child, "KIND"), "No matching");
        rejects(() -> getStaticObjectField(type, "count"), "No matching");
        rejects(() -> newInstance(type), "No matching");
        try {
            callMethod(child, "fail");
            throw new AssertionError();
        } catch (UnsupportedOperationException expected) {
            // Preserve unchecked exceptions thrown by the target.
        }
        try {
            callMethod(child, "checked");
            throw new AssertionError();
        } catch (IllegalStateException e) {
            check(e.getCause() instanceof IOException);
        }
        System.out.println("PASS: reflective access, overloads, ambiguity, static dispatch and exceptions");
    }
}
