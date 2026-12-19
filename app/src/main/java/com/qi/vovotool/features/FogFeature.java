package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.widget.LinearLayout;
import android.widget.TextView;

final class FogFeature extends Feature {
    static final FeatureState FOG_STATE = new FeatureState("fogState", 4, NativeBridge::fogState);
    FogFeature() {
        super(FOG_STATE);
    }
    private TextView status;

    @Override
    void build(FeatureUi ui) {
        LinearLayout layout = ui.card(ui.other);
        ui.text(layout, "去雾", 22);
        ui.toggle(layout, "禁用场景雾（去雾）", "disable_fog", false);
        ui.text(layout, "清除环境雾设置，可能影响天气与远景层次。", 14);
        status = ui.text(layout, "去雾等待游戏连接", 14);
    }

    @Override
    void refresh(boolean fresh) {
        status.setText(fogStatus(FOG_STATE.get()));
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("disable_fog", p.getBoolean("disable_fog", false));
    }

    @Override
    void apply(Context context, Cursor c) {
        NativeBridge.configureFog(flag(c, "disable_fog"));
    }

    static String fogStatus(int[] s) {
        if (s.length != 4)
            return "去雾等待游戏连接";
        if (s[0] < 0)
            return "去雾适配失败，本次未启用（状态 " + s[0] + "）";
        if (s[1] == 0)
            return "去雾保持原样";
        if (s[0] != 1)
            return "去雾等待游戏加载";
        return "去雾已启用 · 已处理 " + s[3] + " 次";
    }
}
