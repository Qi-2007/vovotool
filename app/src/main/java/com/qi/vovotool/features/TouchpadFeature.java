package com.qi.vovotool;

import android.Manifest;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.os.Build;
import android.widget.LinearLayout;
import android.widget.Switch;
import android.widget.TextView;

final class TouchpadFeature extends Feature {
    private TextView rootState;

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
        rootState = ui.text(layout, "未启动", 16);
        Switch touchpadCompat = new Switch(activity);
        touchpadCompat.setText("启用触控板兼容");
        touchpadCompat.setChecked(prefs.getBoolean(Settings.TOUCHPAD_COMPAT, false));
        touchpadCompat.setOnCheckedChangeListener((v, checked) -> {
            prefs.edit().putBoolean(Settings.TOUCHPAD_COMPAT, checked).apply();
            if (checked && Build.VERSION.SDK_INT >= 33
                    && activity.checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)
                            != PackageManager.PERMISSION_GRANTED)
                activity.requestPermissions(new String[] {Manifest.permission.POST_NOTIFICATIONS}, 100);
            RootProxyService.reconcile(activity);
        });
        layout.addView(touchpadCompat);
        ui.text(layout, "开关状态会保存，开启后在启动游戏时自动连接。首次启用请授予 root 权限。", 14);

        ui.text(layout,
                "关闭操控主开关可恢复本次进程的输入基线；完整重载界面请重新启动游戏。模块不修改游戏文件或系统分"
                + "区。",
                14);
    }

    @Override
    void refresh(boolean fresh) {
        rootState.setText(RootProxyService.status);
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        boolean useProxy = p.getBoolean(Settings.TOUCHPAD_COMPAT, false);
        config.put("proxy_port", useProxy ? RootProxyService.port : 0);
        config.put("proxy_token", useProxy ? RootProxyService.token : "");
    }
}
