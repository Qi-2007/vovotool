package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.os.Bundle;
import android.widget.LinearLayout;
import android.widget.TextView;

final class PcInputFeature extends Feature {
    static final FeatureState STATE = new FeatureState("state", 10, NativeBridge::state, true);
    PcInputFeature() {
        super(STATE);
    }

    @Override
    void build(FeatureUi ui) {
        state = ui.connection;
        LinearLayout layout = ui.card(ui.controls);
        ui.toggle(layout, "启用 PC 界面与原生键鼠", "enabled", true);
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("enabled", p.getBoolean("enabled", true));
    }

    @Override
    void apply(Context context, Cursor c) {
        NativeBridge.configure(flag(c, "enabled"), c.getFloat(c.getColumnIndexOrThrow("mouse_scale")),
                flag(c, "capture"), c.getInt(c.getColumnIndexOrThrow("proxy_port")),
                c.getString(c.getColumnIndexOrThrow("proxy_token")),
                c.getFloat(c.getColumnIndexOrThrow("touchpad_gain")));
    }

    @Override
    Bundle localCall(Context context, String method, String arg, Bundle extras) {
        if ("set_enabled".equals(method))
            return setFlag(context, "enabled", arg, true);
        return null;
    }

    private TextView state;

    @Override
    void refresh(boolean fresh) {
        int[] s = STATE.get();
        if (fresh && s.length > 0) {
            switch (s[0]) {
                case 2:
                    state.setText("原神已连接 · 原生键鼠已启用");
                    break;
                case 3:
                    state.setText("原神已连接 · 已恢复输入基线");
                    break;
                case -10:
                    state.setText("当前原神版本不受支持，未应用修改");
                    break;
                case 4:
                    state.setText("原神已连接 · 原生键鼠未启用");
                    break;
                case -1:
                    state.setText("核心输入校验失败，原生键鼠不可用");
                    break;
                case -2:
                case -3:
                    state.setText("核心输入加载失败，请查看 LSPosed 日志");
                    break;
                default:
                    state.setText("模块已连接，等待游戏完成加载");
            }
        } else
            state.setText("等待原神连接 · 请确认 LSPosed 已启用");
    }
}
