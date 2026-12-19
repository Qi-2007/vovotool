package com.qi.vovotool;

import android.os.Bundle;
import java.util.function.Supplier;

/** A named diagnostics field. Only accept arrays matching the existing IPC contract. */
final class FeatureState {
    private static final int[] EMPTY = new int[0];
    final String key;
    private final int size;
    private final boolean allowShort;
    private final Supplier<int[]> read;
    private volatile int[] last = EMPTY;

    FeatureState(String key, int size, Supplier<int[]> read) {
        this(key, size, read, false);
    }

    FeatureState(String key, int size, Supplier<int[]> read, boolean allowShort) {
        this.allowShort = allowShort;
        this.key = key;
        this.size = size;
        this.read = read;
    }

    void collect(Bundle report) {
        if (read != null)
            report.putIntArray(key, read.get());
    }

    boolean accept(Bundle report) {
        int[] value = report.getIntArray(key);
        if (value == null || (allowShort ? value.length > size : value.length != size))
            return false;
        last = value;
        return true;
    }

    void clear() {
        last = EMPTY;
    }
    int[] get() {
        return last;
    }
}
