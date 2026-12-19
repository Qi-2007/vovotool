package com.qi.vovotool;

import java.lang.reflect.Constructor;
import java.lang.reflect.Executable;
import java.lang.reflect.Field;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Method;
import java.lang.reflect.Modifier;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/** Small reflection surface for both framework APIs. Never retain a host class loader. */
final class ModuleReflection {
    private ModuleReflection() {}

    static Class<?> findClass(String name, ClassLoader loader) {
        try {
            return Class.forName(name, false, loader);
        } catch (ClassNotFoundException e) {
            throw new IllegalArgumentException("Class not found: " + name, e);
        }
    }

    static Object callStaticMethod(Class<?> owner, String name, Object... args) {
        return call(owner, null, name, args);
    }

    static Object callMethod(Object receiver, String name, Object... args) {
        return call(receiver.getClass(), receiver, name, args);
    }

    private static Object call(Class<?> owner, Object receiver, String name, Object[] args) {
        List<Executable> candidates = new ArrayList<>();
        for (Class<?> c = owner; c != null; c = c.getSuperclass()) {
            for (Method m : c.getDeclaredMethods()) {
                if (m.getName().equals(name) && !m.isBridge()
                        && Modifier.isStatic(m.getModifiers()) == (receiver == null))
                    candidates.add(m);
            }
        }
        if (receiver != null) {
            for (Method m : owner.getMethods()) {
                if (m.isDefault() && !m.isBridge() && m.getName().equals(name)) candidates.add(m);
            }
        }
        return invoke(owner.getName() + "." + name, candidates, receiver, args);
    }

    static Object newInstance(Class<?> type, Object... args) {
        return invoke(type.getName(), new ArrayList<>(Arrays.asList(type.getDeclaredConstructors())), null, args);
    }

    private static Object invoke(String name, List<Executable> candidates, Object receiver, Object[] args) {
        candidates.removeIf(member -> !matches(member.getParameterTypes(), args));
        if (candidates.isEmpty()) throw new IllegalArgumentException("No matching member: " + name);

        // Visit derived classes first, so overrides win for identical parameter lists. A winner
        // must dominate every alternative, including overloads encountered later in the list.
        for (Executable member : candidates) {
            Class<?>[] types = member.getParameterTypes();
            boolean best = true;
            for (Executable other : candidates) {
                if (other != member && !atLeastAsSpecific(types, other.getParameterTypes())) {
                    best = false;
                    break;
                }
            }
            if (!best) continue;
            try {
                member.setAccessible(true);
                if (member instanceof Method) return ((Method) member).invoke(receiver, args);
                return ((Constructor<?>) member).newInstance(args);
            } catch (InvocationTargetException e) {
                Throwable cause = e.getCause();
                if (cause instanceof RuntimeException) throw (RuntimeException) cause;
                if (cause instanceof Error) throw (Error) cause;
                throw new IllegalStateException("Invocation failed: " + name, cause);
            } catch (ReflectiveOperationException e) {
                throw new IllegalStateException("Cannot invoke: " + name, e);
            }
        }
        throw new IllegalArgumentException("Ambiguous member: " + name);
    }

    private static boolean matches(Class<?>[] types, Object[] args) {
        if (types.length != args.length) return false;
        for (int i = 0; i < types.length; i++) {
            if (args[i] == null ? types[i].isPrimitive() : !boxed(types[i]).isInstance(args[i])) return false;
        }
        return true;
    }

    private static boolean atLeastAsSpecific(Class<?>[] types, Class<?>[] other) {
        for (int i = 0; i < types.length; i++) {
            if (types[i] == other[i]) continue;
            Class<?> a = boxed(types[i]), b = boxed(other[i]);
            // Arguments arrive as objects. Prefer Integer over int when both are declared.
            if (a == b ? types[i].isPrimitive() : !b.isAssignableFrom(a)) return false;
        }
        return true;
    }

    private static Class<?> boxed(Class<?> type) {
        if (!type.isPrimitive()) return type;
        if (type == boolean.class) return Boolean.class;
        if (type == int.class) return Integer.class;
        if (type == long.class) return Long.class;
        if (type == byte.class) return Byte.class;
        if (type == short.class) return Short.class;
        if (type == char.class) return Character.class;
        if (type == float.class) return Float.class;
        if (type == double.class) return Double.class;
        throw new IllegalArgumentException("Unexpected parameter type: " + type);
    }

    private static Field field(Class<?> owner, String name, boolean isStatic) {
        for (Class<?> c = owner; c != null; c = c.getSuperclass()) {
            try {
                Field f = c.getDeclaredField(name);
                if (Modifier.isStatic(f.getModifiers()) != isStatic) continue;
                f.setAccessible(true);
                return f;
            } catch (NoSuchFieldException ignored) {
                // A superclass can still declare this field.
            }
        }
        throw new IllegalArgumentException("No matching field: " + owner.getName() + "." + name);
    }

    static Object getStaticObjectField(Class<?> owner, String name) {
        return read(owner, null, name);
    }

    static Object getObjectField(Object receiver, String name) {
        return read(receiver.getClass(), receiver, name);
    }

    private static Object read(Class<?> owner, Object receiver, String name) {
        try {
            return field(owner, name, receiver == null).get(receiver);
        } catch (IllegalAccessException e) {
            throw new IllegalStateException(e);
        }
    }

    static int getIntField(Object receiver, String name) {
        return (Integer) getObjectField(receiver, name);
    }

    static void setIntField(Object receiver, String name, int value) {
        try {
            field(receiver.getClass(), name, false).setInt(receiver, value);
        } catch (IllegalAccessException e) {
            throw new IllegalStateException(e);
        }
    }
}
