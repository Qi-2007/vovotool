package com.qi.vovotool;

import android.content.SharedPreferences;
import android.widget.LinearLayout;

final class QrLoginFeature extends Feature {
    static final FeatureState QR_STATE = new FeatureState("qrState", 5, QrLoginBridge::state);
    QrLoginFeature() {
        super(QR_STATE);
    }

    @Override
    void build(FeatureUi ui) {
        if (!Settings.GAME.equals(Settings.activeGame(ui.activity)))
            return;
        LinearLayout layout = ui.card(ui.other);
        ui.toggle(layout, "扫码登录入口", "qr_login", true);
        ui.text(layout, "在国服账号弹窗左上角添加扫码登录入口。", 14);
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("qr_login", Settings.GAME.equals(config.game) && Settings.effective(p, "qr_login", true));
    }
}
