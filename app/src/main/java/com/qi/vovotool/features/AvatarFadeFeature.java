package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.os.Bundle;
import android.widget.LinearLayout;
import android.widget.TextView;

final class AvatarFadeFeature extends Feature {
    static final FeatureState AVATAR_FADE_STATE =
            new FeatureState("avatarFadeState", 8, NativeBridge::avatarFadeState);
    AvatarFadeFeature() {
        super(AVATAR_FADE_STATE);
    }
    private TextView avatarFadeState;

    @Override
    void build(FeatureUi ui) {
        LinearLayout layout = ui.card(ui.graphics);
        ui.toggle(layout, "反角色虚化", "disable_character_fade", true);
        avatarFadeState = ui.text(layout, "反角色虚化等待游戏连接", 14);
    }

    @Override
    void refresh(boolean fresh) {
        int[] fade = AVATAR_FADE_STATE.get();
        if (fresh && fade.length == 8) {
            if (fade[0] < 0)
                avatarFadeState.setText("反角色虚化加载失败 · " + fade[0]);
            else if (fade[1] == 0)
                avatarFadeState.setText("角色镜头虚化保持原样");
            else
                avatarFadeState.setText(fade[2] > 0 ? "反角色虚化已就绪" : "等待场景角色");
        } else
            avatarFadeState.setText("反角色虚化等待游戏连接");
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("disable_character_fade", p.getBoolean("disable_character_fade", true));
    }

    @Override
    void apply(Context context, Cursor c) {
        NativeBridge.configureAvatarFade(flag(c, "disable_character_fade"));
    }

    @Override
    Bundle localCall(Context context, String method, String arg, Bundle extras) {
        if ("set_avatar_fade".equals(method))
            return setFlag(context, "disable_character_fade", arg, true);
        return null;
    }
}
