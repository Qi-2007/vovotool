package com.qi.vovotool;

import android.Manifest;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.os.Build;
import android.view.View;
import android.widget.LinearLayout;
import android.widget.Switch;
import android.widget.TextView;

final class TouchpadFeature extends Feature {
    private TextView rootState;
    private Switch touchpadCompat;
    private final Runnable statusChanged = () -> rootState.post(this::updateStatus);

    @Override
    void build(FeatureUi ui) {
        MainActivity activity = ui.activity;
        SharedPreferences prefs = ui.prefs;
        LinearLayout layout = ui.card(ui.controls);
        ui.text(layout, "触控板兼容", 22);
        ui.text(layout,
                "外接鼠标无需启动此项。仅适配 Lenovo 磁吸键盘的触控板，其他品牌请自行尝试。需要对模块进行 root "
                + "授权。",
                16);
        rootState = ui.text(layout, "", 16);
        touchpadCompat = new Switch(activity);
        touchpadCompat.setText("启用触控板兼容");
        touchpadCompat.setChecked(prefs.getBoolean(Settings.TOUCHPAD_COMPAT, false));
        touchpadCompat.setOnCheckedChangeListener((v, checked) -> {
            prefs.edit().putBoolean(Settings.TOUCHPAD_COMPAT, checked).apply();
            if (checked && Build.VERSION.SDK_INT >= 33
                    && activity.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)
                            != PackageManager.PERMISSION_GRANTED)
                activity.requestPermissions(new String[] {Manifest.permission.POST_NOTIFICATIONS}, 100);
            RootProxyService.reconcile(activity);
            updateStatus();
        });
        layout.addView(touchpadCompat);
        ui.text(layout, "开启后，游戏会唤起沃沃头后台连接触控板服务。首次启用请授予 root 权限。", 14);

        ui.text(layout,
                "关闭操控主开关可恢复本次进程的输入基线；完整重载界面请重新启动游戏。模块不修改游戏文件或系统分"
                + "区。",
                14);
    }

    @Override
    void resume() {
        RootProxyService.addStatusListener(statusChanged);
        updateStatus();
    }

    @Override
    void pause() {
        RootProxyService.removeStatusListener(statusChanged);
    }

    private void updateStatus() {
        boolean enabled = touchpadCompat.isChecked();
        rootState.setVisibility(enabled ? View.VISIBLE : View.GONE);
        if (enabled) rootState.setText("触控板服务 · " + RootProxyService.status);
    }
}
