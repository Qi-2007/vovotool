package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.os.Bundle;
import android.widget.LinearLayout;
import android.widget.TextView;

final class AvatarSwitchFeature extends Feature {
    static final FeatureState AVATAR_SWITCH_STATE =
            new FeatureState("avatarSwitchState", 14, NativeBridge::avatarSwitchState);
    static final FeatureState AVATAR_SWITCH_TRACE_STATE =
            new FeatureState("avatarSwitchTraceState", 14, NativeBridge::avatarSwitchTraceState);
    AvatarSwitchFeature() {
        super(AVATAR_SWITCH_STATE, AVATAR_SWITCH_TRACE_STATE);
    }
    private TextView avatarSwitchState;

    @Override
    void build(FeatureUi ui) {
        LinearLayout layout = ui.card(ui.other);
        ui.toggle(layout, "取消切换角色冷却", "no_avatar_switch_cd", false);
        ui.text(layout, "在大世界快速切人，并移除头像倒计时。极快连按仍可能被游戏服务器拒绝。", 14);
        avatarSwitchState = ui.text(layout, "切人冷却功能等待游戏连接", 14);
    }

    @Override
    void refresh(boolean fresh) {
        int[] sw = AVATAR_SWITCH_STATE.get();
        if (fresh && sw.length == 14) {
            if (sw[0] < 0)
                avatarSwitchState.setText("切人冷却适配失败，本次未启用");
            else if (sw[1] == 0)
                avatarSwitchState.setText("切人冷却保持原样");
            else if (sw[0] == 1)
                avatarSwitchState.setText("快速切人已启用 · 头像倒计时已移除");
            else
                avatarSwitchState.setText("切人冷却功能等待加载");
        } else
            avatarSwitchState.setText("切人冷却功能等待游戏连接");
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("no_avatar_switch_cd", Settings.effective(p, "no_avatar_switch_cd", false));
    }

    @Override
    void apply(Context context, Cursor c) {
        NativeBridge.configureAvatarSwitch(flag(c, "no_avatar_switch_cd"));
    }

    @Override
    Bundle localCall(Context context, String method, String arg, Bundle extras) {
        if ("set_avatar_switch_cd".equals(method))
            return setFlag(context, "no_avatar_switch_cd", arg, true);
        return null;
    }
}
