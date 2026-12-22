package com.qi.vovotool;

import android.content.Context;

public final class NativeBridge {
    private static boolean loaded;
    private NativeBridge() {}
    public static synchronized void load(Context context) throws Exception {
        if (loaded) return;
        try { System.loadLibrary("gipc"); }
        catch (UnsatisfiedLinkError first) {
            Context module = context.createPackageContext(Settings.PACKAGE, Context.CONTEXT_IGNORE_SECURITY);
            System.load(module.getApplicationInfo().nativeLibraryDir + "/libgipc.so");
        }
        loaded = true;
    }
    public static native void configure(boolean enabled, float scale, boolean capture, int port, String token, float touchpadGain);
    public static native int[] state();
    public static native void configurePickup(String[] labels);
    public static native int[] pickupState();
    public static native void setCaptureState(boolean captured, boolean focused);
    public static native void motion(float x, float y, float vertical, float horizontal, int buttons);
    public static native boolean key(int code, boolean down);
    public static native void configureUid(boolean hidden);
    public static native int[] uidState();
    public static native void configureCraft(boolean enabled);
    public static native boolean craftKey(boolean down);
    public static native int[] craftState();
    public static native void configureExpedition(boolean enabled);
    public static native boolean expeditionKey(boolean down);
    public static native int[] expeditionState();
    public static native void configureDaily(boolean enabled);
    public static native boolean dailyKey(boolean down);
    public static native int[] dailyState();
    static native long queueGameNotice(String message);
    static native boolean takeGameNoticeFallback(long ticket);
    public static native void configureFocusGuard(boolean active);
    public static native int[] focusState();
    public static native void configureGraphics(boolean enabled,boolean resolution,int width,int height,int nativeWidth,int nativeHeight,int fps,boolean effects,int vegetation,int path);
    public static native void requestRenderCapture(long token);
    public static native String renderProbe();
    public static native int[] graphicsState();
    public static native int[] renderState();
    public static native int[] photoState();
    public static native int[] lookState();
    public static native void requestLookRefresh(long token);
    public static native void noteTouch(int action);
    public static native int[] touchLookState();
    public static native int[] mapMouseState();
    public static native void configureTeamLoading(boolean enabled);
    public static native int[] teamLoadingState();
    public static native void configureTeleport(boolean enabled);
    public static native int[] teleportState();
    public static native void configureClockSpeedup(boolean enabled);
    public static native int[] clockSpeedupState();
    public static native void configureAvatarFade(boolean enabled);
    public static native int[] avatarFadeState();
    public static native void configureDamageText(boolean hide);
    public static native int[] damageTextState();
    public static native void configureUnderwaterMask(boolean disable);
    public static native int[] underwaterMaskState();
    public static native void configureCameraCollision(boolean disabled);
    public static native int[] cameraCollisionState();
    public static native void configureClimbRecenter(boolean disabled);
    public static native int[] climbRecenterState();
    public static native void configureFov(boolean enabled,float value,boolean preserveAim);
    public static native int[] fovState();
    public static native void configureBurstAnimation(boolean enabled);
    public static native int[] burstAnimationState();
    public static native void configureFog(boolean enabled);
    public static native int[] fogState();
}
