package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.widget.LinearLayout;
import android.widget.TextView;

final class EventCameraFeature extends Feature {
    static final FeatureState BURST_ANIMATION_STATE =
            new FeatureState("burstAnimationState", 4, NativeBridge::burstAnimationState);
    EventCameraFeature() {
        super(BURST_ANIMATION_STATE);
    }
    private TextView status;

    @Override
    void build(FeatureUi ui) {
        LinearLayout layout = ui.card(ui.other);
        ui.text(layout, "大招动画镜头", 22);
        ui.toggle(layout, "禁用大招动画镜头（EventCamera）", "disable_burst_anim", false);
        ui.text(layout, "拦截大招特写等 EventCamera 镜头事件；角色动作与部分特效仍会播放。", 14);
        status = ui.text(layout, "大招动画镜头等待游戏连接", 14);
    }

    @Override
    void refresh(boolean fresh) {
        status.setText(burstStatus(BURST_ANIMATION_STATE.get()));
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("disable_burst_anim", p.getBoolean("disable_burst_anim", false));
    }

    @Override
    void apply(Context context, Cursor c) {
        NativeBridge.configureBurstAnimation(flag(c, "disable_burst_anim"));
    }

    static String burstStatus(int[] s) {
        if (s.length != 4)
            return "大招动画镜头等待游戏连接";
        if (s[0] < 0)
            return "大招动画镜头适配失败，本次未启用（状态 " + s[0] + "）";
        if (s[1] == 0)
            return "大招动画镜头保持原样";
        if (s[0] != 1)
            return "大招动画镜头等待游戏加载";
        return "大招动画镜头已禁用 · 已跳过 " + s[3] + " 次";
    }
}
