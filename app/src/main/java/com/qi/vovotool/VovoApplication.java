package com.qi.vovotool;

import android.app.Application;
import android.content.SharedPreferences;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.Looper;
import android.util.Log;
import io.github.libxposed.service.XposedService;
import io.github.libxposed.service.XposedServiceHelper;

/** The settings app owns local storage. Only this process writes the two framework snapshots. */
public final class VovoApplication extends Application implements XposedServiceHelper.OnServiceListener,
        SharedPreferences.OnSharedPreferenceChangeListener {
    private final Handler main = new Handler(Looper.getMainLooper());
    private final FeatureRegistry features = new FeatureRegistry();
    private SharedPreferences cn, os;
    private Handler worker;
    private XposedService service;
    private final Runnable sync = this::publish;
    private int retries;
    private String warning = "尚未同步设置，请确认框架支持远程配置，且已启用沃沃头。";
    private Runnable observer;

    @Override public void onCreate() {
        super.onCreate();
        cn = Settings.preferencesFor(this, Settings.GAME);
        os = Settings.preferencesFor(this, Settings.GAME_OS);
        cn.registerOnSharedPreferenceChangeListener(this);
        os.registerOnSharedPreferenceChangeListener(this);
        HandlerThread thread = new HandlerThread("vovotoolSync");
        thread.start();
        worker = new Handler(thread.getLooper());
        XposedServiceHelper.registerListener(this);
    }

    @Override public void onServiceBind(XposedService bound) {
        worker.post(() -> {
            service = bound;
            retries = 0;
            schedule();
        });
    }

    @Override public void onServiceDied(XposedService dead) {
        worker.post(() -> {
            if (service != dead) return;
            service = null;
            worker.removeCallbacks(sync);
            warn("框架服务已断开，重新连接后会同步本地设置。");
        });
    }

    @Override public void onSharedPreferenceChanged(SharedPreferences prefs, String key) {
        if (key == null || Settings.REPORT_ENABLED.equals(key) || DeveloperMode.LEVEL_KEY.equals(key)) {
            synchronized (ConfigProvider.class) {
                if (prefs == Settings.preferences(this) && !Settings.reporting(prefs)) ConfigProvider.clearReports();
            }
        }
        schedule();
    }

    private void schedule() {
        worker.removeCallbacks(sync);
        worker.post(sync);
    }

    private void publish() {
        if (service == null) return;
        // commit() updates the service library's cache even on IPC failure. Force a fresh write on retry.
        boolean cnReady = publish(Settings.GAME, cn);
        boolean osReady = publish(Settings.GAME_OS, os);
        if (cnReady && osReady) {
            retries = 0;
            warn(null);
        } else {
            warn("设置已保存在本机，但同步失败。请检查框架服务后重新打开沃沃头。");
            if (++retries <= 3) worker.postDelayed(sync, 1000L << (retries - 1));
        }
    }

    private boolean publish(String game, SharedPreferences local) {
        try {
            GameConfig config = features.config(local, game);
            if (config.needsBackend()) Settings.grantGameAccess(this, game);
            return write(service, game, config, retries != 0);
        } catch (Exception error) {
            Log.w("vovotool", "Failed to sync settings for " + game, error);
            return false;
        }
    }

    static boolean write(XposedService service, String game, GameConfig config, boolean force)
            throws org.json.JSONException {
        String data = config.encode();
        SharedPreferences remote = service.getRemotePreferences(Settings.group(game));
        if (!force && data.equals(remote.getString(GameConfig.KEY, null))) return true;
        return remote.edit().putString(GameConfig.KEY, data).commit();
    }

    private void warn(String message) {
        main.post(() -> {
            warning = message;
            if (observer != null) observer.run();
        });
    }

    void observe(Runnable callback) {
        observer = callback;
        if (observer != null) {
            observer.run();
            schedule();
        }
    }

    String warning() { return warning; }
}
