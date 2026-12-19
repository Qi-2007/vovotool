package com.qi.vovotool;

import android.content.Context;
import android.database.Cursor;
import android.os.Bundle;

final class RenderProbeFeature extends Feature {
    static final FeatureState RENDER_STATE = new FeatureState("renderState", 12, NativeBridge::renderState);
    RenderProbeFeature() {
        super(RENDER_STATE);
    }
    private String lastSent = "{}";

    @Override
    void commands(android.content.SharedPreferences prefs, Bundle result) {
        result.putLong("render_capture", renderCaptureToken);
    }

    @Override
    void beforeReport(Cursor c) {
        NativeBridge.requestRenderCapture(c.getLong(c.getColumnIndexOrThrow("render_capture")));
    }

    @Override
    void poll(Cursor c, Bundle report, CaptureController controller) {
        String probe = NativeBridge.renderProbe();
        if (!"{}".equals(probe) && !probe.equals(lastSent)) {
            report.putString("renderProbe", probe);
            lastSent = probe;
        }
    }

    private volatile long renderCaptureToken;
    private volatile String lastRenderProbe = "{}";

    @Override
    void clear() {
        renderCaptureToken = 0;
        lastRenderProbe = "{}";
    }

    @Override
    void accept(Bundle report) {
        String probe = report.getString("renderProbe");
        if (probe != null && probe.length() <= 700000)
            lastRenderProbe = probe;
    }

    @Override
    Bundle localCall(Context context, String method, String arg, Bundle extras) {
        if (("set_render_path".equals(method) || "capture_render".equals(method)
                    || "render_probe".equals(method))) {
            Bundle result = new Bundle();
            if ("set_render_path".equals(method)) {
                int path = Integer.parseInt(arg);
                if (path < 0 || path > 3)
                    throw new IllegalArgumentException("Expected 0, 1, 2 or 3");
                Settings.preferences(context).edit().putInt("render_path", path).commit();
            } else if ("capture_render".equals(method)) {
                renderCaptureToken = System.currentTimeMillis();
                lastRenderProbe = "{}";
                result.putLong("token", renderCaptureToken);
            } else
                result.putString("probe", lastRenderProbe);
            return result;
        }
        return null;
    }
}
