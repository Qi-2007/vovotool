package com.qi.vovotool;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.net.Uri;
import android.os.Binder;
import android.os.Bundle;
import android.os.Process;

public final class ConfigProvider extends ContentProvider {
    static volatile long lastReport;
    private static final FeatureRegistry FEATURES = new FeatureRegistry();
    static volatile int[] lastSystemFpsState = new int[0];
    @Override
    public boolean onCreate() {
        return true;
    }
    static void clearReports() {
        lastReport = 0;
        lastSystemFpsState = new int[0];
        FEATURES.clear();
    }
    private void checkSystemCaller() {
        int uid = Binder.getCallingUid();
        if (uid == Process.myUid())
            return;
        try {
            if (uid == getContext().getPackageManager().getPackageUid(SystemFpsUnlock.OWNER, 0))
                return;
        } catch (Exception error) {
            // Package visibility may hide PowerKeeper from us; fall back to the
            // package names registered for the calling UID.
            String[] packages = getContext().getPackageManager().getPackagesForUid(uid);
            if (packages != null)
                for (String name : packages)
                    if (SystemFpsUnlock.OWNER.equals(name))
                        return;
        }
        throw new SecurityException("Only the HyperOS power service may report system FPS");
    }
    @Override
    public Cursor query(Uri uri, String[] projection, String selection, String[] args, String sort) {
        throw new UnsupportedOperationException("Configuration is served by the framework");
    }

    private Bundle exchange(String game, boolean touchpad, Bundle report) {
        SharedPreferences prefs = Settings.preferencesFor(getContext(), game);
        Bundle result = new Bundle();
        if (touchpad && prefs.getBoolean(Settings.TOUCHPAD_COMPAT, false)) {
            long identity = Binder.clearCallingIdentity();
            try {
                if (!RootProxyService.reconcile(getContext())) result.putBoolean("start_deferred", true);
                result.putInt("proxy_port", RootProxyService.port);
                result.putString("proxy_token", RootProxyService.token);
            } finally {
                Binder.restoreCallingIdentity(identity);
            }
        }
        synchronized (ConfigProvider.class) {
            if (report != null && game.equals(Settings.activeGame(getContext())) && Settings.reporting(prefs)) {
                FEATURES.accept(report);
                int[] state = report.getIntArray("state");
                if (state != null && state.length <= 10) lastReport = System.currentTimeMillis();
                FEATURES.commands(prefs, result);
            }
        }
        return result;
    }

    @Override
    public Bundle call(String method, String arg, Bundle extras) {
        if ("report_system_fps".equals(method) && extras != null) {
            checkSystemCaller();
            int[] state = extras.getIntArray("systemFpsState");
            synchronized (ConfigProvider.class) {
                if (Settings.activeGame(getContext()).equals(arg) && state != null && state.length == 4
                        && Settings.reporting(Settings.preferences(getContext()))) lastSystemFpsState = state;
            }
            return Bundle.EMPTY;
        }
        if ("diagnostics".equals(method)
                && (Binder.getCallingUid() == 0 || Binder.getCallingUid() == Process.myUid())) {
            Bundle result = new Bundle();
            result.putInt("developerLevel", Settings.developerLevel(Settings.preferences(getContext())));
            result.putBoolean("reporting", Settings.reporting(Settings.preferences(getContext())));
            result.putLong("lastReport", lastReport);
            FEATURES.diagnostics(result);
            result.putBoolean("touchpadCompat",
                    Settings.preferences(getContext()).getBoolean(Settings.TOUCHPAD_COMPAT, false));
            result.putString("rootStatus", RootProxyService.status);
            result.putInt("proxyPort", RootProxyService.port);
            result.putIntArray("systemFpsState", lastSystemFpsState);
            return result;
        }
        if (Binder.getCallingUid() == 0 || Binder.getCallingUid() == Process.myUid()) {
            if (("capture_render".equals(method) || "recalculate_look".equals(method)
                    || "unlock_regions".equals(method)) && !Settings.reporting(Settings.preferences(getContext())))
                return Bundle.EMPTY;
            Bundle response = FEATURES.localCall(getContext(), method, arg, extras);
            if (response != null)
                return response;
        }
        if ("exchange".equals(method)) {
            String game = Settings.gameForCaller(getContext(), Binder.getCallingUid());
            return exchange(game, Settings.TOUCHPAD_COMPAT.equals(arg), extras);
        }
        throw new UnsupportedOperationException("Unknown runtime method");
    }
    @Override
    public String getType(Uri uri) {
        return "vnd.android.cursor.item/vnd.giinput.config";
    }
    @Override
    public Uri insert(Uri uri, ContentValues v) {
        throw new UnsupportedOperationException();
    }
    @Override
    public int update(Uri uri, ContentValues v, String s, String[] a) {
        throw new UnsupportedOperationException();
    }
    @Override
    public int delete(Uri uri, String s, String[] a) {
        throw new UnsupportedOperationException();
    }
}
