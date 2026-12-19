package com.qi.vovotool;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.Binder;
import android.os.Bundle;
import android.os.Process;

public final class ConfigProvider extends ContentProvider {
    static final String SYSTEM_FPS_PATH = "system_fps";
    static volatile long lastReport;
    private static final FeatureRegistry FEATURES = new FeatureRegistry();
    static volatile int[] lastSystemFpsState = new int[0];
    @Override
    public boolean onCreate() {
        Settings.grantGameAccess(getContext());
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
        throw new SecurityException("Only the HyperOS power service may read the frame rate policy");
    }
    @Override
    public Cursor query(Uri uri, String[] projection, String selection, String[] args, String sort) {
        if (SYSTEM_FPS_PATH.equals(uri.getLastPathSegment()))
            return systemFpsCursor(uri.getQueryParameter("game"));
        String game = Settings.gameForCaller(getContext(), Binder.getCallingUid());
        long identity = Binder.clearCallingIdentity();
        try {
            RootProxyService.reconcile(getContext());
        } finally {
            Binder.restoreCallingIdentity(identity);
        }
        // 游戏进程按自己的包名读对应区服的配置，主页选择只决定启动哪个游戏。
        SharedPreferences p = Settings.preferencesFor(getContext(), game);
        synchronized (ConfigProvider.class) {
            boolean selected = game.equals(Settings.activeGame(getContext()));
            return FEATURES.config(p, game, selected);
        }
    }
    /** Narrow view for the HyperOS power service: frame rate policy only, no side effects. */
    private Cursor systemFpsCursor(String game) {
        checkSystemCaller();
        if (!Settings.isGame(game))
            throw new IllegalArgumentException("Unknown game");
        SharedPreferences p = Settings.preferencesFor(getContext(), game);
        // The system policy only matters while the module actually overrides the game's
        // frame cap. It must not depend on the PC UI/native input switch.
        boolean active = p.getBoolean("graphics_enabled", false) && p.getBoolean("system_fps_unlock", false);
        MatrixCursor result = new MatrixCursor(new String[] {"active", "target_fps"});
        result.addRow(new Object[] {active ? 1 : 0, p.getInt("target_fps", 0)});
        return result;
    }
    @Override
    public Bundle call(String method, String arg, Bundle extras) {
        if ("report_system_fps".equals(method) && extras != null) {
            checkSystemCaller();
            int[] state = extras.getIntArray("systemFpsState");
            if (Settings.activeGame(getContext()).equals(arg) && state != null && state.length == 4)
                lastSystemFpsState = state;
            return Bundle.EMPTY;
        }
        if ("diagnostics".equals(method)
                && (Binder.getCallingUid() == 0 || Binder.getCallingUid() == Process.myUid())) {
            Bundle result = new Bundle();
            result.putInt("developerLevel", Settings.developerLevel(Settings.preferences(getContext())));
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
            Bundle response = FEATURES.localCall(getContext(), method, arg, extras);
            if (response != null)
                return response;
        }
        String game = Settings.gameForCaller(getContext(), Binder.getCallingUid());
        synchronized (ConfigProvider.class) {
            if (!game.equals(Settings.activeGame(getContext())))
                return Bundle.EMPTY;
            if ("report".equals(method) && extras != null) {
                FEATURES.accept(extras);
                int[] state = extras.getIntArray("state");
                if (state != null && state.length <= 10)
                    lastReport = System.currentTimeMillis();
            }
            return Bundle.EMPTY;
        }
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
