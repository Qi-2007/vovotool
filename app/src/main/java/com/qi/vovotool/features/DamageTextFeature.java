package com.qi.vovotool;

import android.content.Context;
import android.database.Cursor;
import android.os.Bundle;
import android.widget.LinearLayout;
import android.widget.TextView;

final class DamageTextFeature extends Feature {
    static final String KEY = "hide_damage_text";
    static final FeatureState DAMAGE_TEXT_STATE =
            new FeatureState("damageTextState", 2, NativeBridge::damageTextState);
    private TextView status;

    DamageTextFeature() {
        super(DAMAGE_TEXT_STATE);
    }

    @Override
    void build(FeatureUi ui) {
        LinearLayout layout = ui.card(ui.graphics);
        ui.toggle(layout, "隐藏伤害跳字", KEY, false);
        status = ui.reportStatus(layout);
    }

    @Override
    void refresh(boolean fresh) {
        int[] state = DAMAGE_TEXT_STATE.get();
        if (!fresh || state.length != 2)
            status.setText("等待游戏连接");
        else if (state[0] < 0)
            status.setText("隐藏伤害跳字适配失败（状态 " + state[0] + "）");
        else if (state[0] != 1)
            status.setText("等待游戏加载");
        else
            status.setText(state[1] != 0 ? "已隐藏伤害跳字" : "伤害跳字保持原样");
    }

    @Override
    void write(FeatureConfig config) {
        config.put(KEY, config.prefs.getBoolean(KEY, false));
    }

    @Override
    void apply(Context context, Cursor c) {
        NativeBridge.configureDamageText(flag(c, KEY));
    }

    @Override
    Bundle localCall(Context context, String method, String arg, Bundle extras) {
        if ("set_hide_damage_text".equals(method))
            return setFlag(context, KEY, arg, true);
        return null;
    }
}
