package com.qi.vovotool;

import android.content.Context;
import android.database.Cursor;
import android.os.Bundle;
import android.widget.LinearLayout;
import android.widget.TextView;

/** Opt-in graphics switches with live updates and a [status, enabled] report. */
abstract class GraphicsToggleFeature extends Feature {
    private final String key, label, original;
    private TextView status;

    GraphicsToggleFeature(String key, String label, String original, FeatureState state) {
        super(state);
        this.key = key;
        this.label = label;
        this.original = original;
    }

    abstract void configure(boolean enabled);

    @Override
    void build(FeatureUi ui) {
        LinearLayout layout = ui.card(ui.graphics);
        ui.toggle(layout, label, key, false);
        status = ui.reportStatus(layout);
    }

    @Override
    void refresh(boolean fresh) {
        int[] state = states[0].get();
        if (!fresh || state.length != 2)
            status.setText("等待游戏连接");
        else if (state[0] < 0)
            status.setText(label + "适配失败（状态 " + state[0] + "）");
        else if (state[0] != 1)
            status.setText("等待游戏加载");
        else
            status.setText(state[1] != 0 ? "已" + label : original);
    }

    @Override
    void write(FeatureConfig config) {
        config.put(key, config.prefs.getBoolean(key, false));
    }

    @Override
    void apply(Context context, Cursor c) {
        configure(flag(c, key));
    }

    @Override
    Bundle localCall(Context context, String method, String arg, Bundle extras) {
        if (("set_" + key).equals(method))
            return setFlag(context, key, arg, true);
        return null;
    }
}
