package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.os.Bundle;
import android.widget.LinearLayout;
import android.widget.TextView;

final class ClockSpeedupFeature extends Feature {
    static final String KEY = "clock_speedup";
    static final FeatureState CLOCK_SPEEDUP_STATE =
            new FeatureState("clockSpeedupState", 3, NativeBridge::clockSpeedupState);
    private SharedPreferences prefs;
    private TextView status;

    ClockSpeedupFeature() {
        super(CLOCK_SPEEDUP_STATE);
    }

    @Override
    void build(FeatureUi ui) {
        prefs = ui.prefs;
        LinearLayout layout = ui.card(ui.other);
        ui.toggle(layout, "快速调整时间", KEY, false);
        ui.text(layout, "在派蒙菜单的时钟中选好时间并确认后，跳过等待。游戏原有的调时限制仍然有效。", 14);
        status = ui.reportStatus(layout);
    }

    @Override
    void refresh(boolean fresh) {
        int[] state = CLOCK_SPEEDUP_STATE.get();
        if (!Settings.effective(prefs, KEY, false))
            status.setText("调整时间保持原速");
        else if (!fresh || state.length != 3)
            status.setText("等待游戏连接");
        else if (state[0] < 0)
            status.setText("快速调整时间适配失败，本次已停用");
        else if (state[0] != 1 || state[1] == 0)
            status.setText("快速调整时间等待生效");
        else
            status.setText("已就绪 · 已加速 " + state[2] + " 次");
    }

    @Override
    void write(FeatureConfig config) {
        config.put(KEY, Settings.effective(config.prefs, KEY, false));
    }

    @Override
    void apply(Context context, Cursor c) {
        NativeBridge.configureClockSpeedup(flag(c, KEY));
    }

    @Override
    Bundle localCall(Context context, String method, String arg, Bundle extras) {
        if ("set_clock_speedup".equals(method))
            return setFlag(context, KEY, arg, true);
        return null;
    }
}
