package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.widget.LinearLayout;
import android.widget.TextView;

final class TeleportAnimationFeature extends Feature {
    static final FeatureState TELEPORT_STATE =
            new FeatureState("teleportState", 5, NativeBridge::teleportState);
    TeleportAnimationFeature() {
        super(TELEPORT_STATE);
    }
    private TextView teleportState;
    private SharedPreferences prefs;

    @Override
    void build(FeatureUi ui) {
        prefs = ui.prefs;
        LinearLayout layout = ui.card(ui.other);
        ui.toggle(layout, "取消传送动画", "skip_teleport_animation", false);
        ui.text(layout, "跳过部分传送动画，缩短黑屏时间。跨场景时仍需等待资源加载。", 14);
        teleportState = ui.text(layout, "等待游戏连接", 14);
    }

    @Override
    void refresh(boolean fresh) {
        int[] tp = TELEPORT_STATE.get();
        if (!Settings.effective(prefs, "skip_teleport_animation", false))
            teleportState.setText("传送动画保持原样");
        else if (!fresh || tp.length != 5)
            teleportState.setText("等待游戏连接");
        else if (tp[0] < 0)
            teleportState.setText("传送动画适配失败，本次已停用");
        else if (tp[0] == 0 || tp[1] == 0)
            teleportState.setText("传送动画设置等待生效");
        else
            teleportState.setText("已就绪 · 跳过动画 " + tp[2] + " 次 · 缩短黑屏 " + tp[3] + " 次 · 减少等待 "
                    + tp[4] + " 次");
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("skip_teleport_animation", Settings.effective(p, "skip_teleport_animation", false));
    }

    @Override
    void apply(Context context, Cursor c) {
        NativeBridge.configureTeleport(flag(c, "skip_teleport_animation"));
    }
}
