package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.os.Bundle;
import android.widget.LinearLayout;
import android.widget.TextView;

final class UidVisibilityFeature extends Feature {
    static final FeatureState UID_STATE = new FeatureState("uidState", 5, NativeBridge::uidState);
    UidVisibilityFeature() {
        super(UID_STATE);
    }
    private TextView uidState;

    @Override
    void build(FeatureUi ui) {
        LinearLayout layout = ui.card(ui.other);
        ui.toggle(layout, "隐藏 UID（右下角及派蒙菜单）", "hide_uid", true);
        uidState = ui.text(layout, "等待 UID 显示组件", 14);
    }

    @Override
    void refresh(boolean fresh) {
        int[] u = UID_STATE.get();
        if (fresh && u.length == 5) {
            switch (u[0]) {
                case 2:
                    uidState.setText("已隐藏 UID");
                    break;
                case 3:
                    uidState.setText("UID 显示已恢复");
                    break;
                case -1:
                    uidState.setText("UID 隐藏校验失败，本次未启用");
                    break;
                case -2:
                    uidState.setText("UID 文字校验失败，本次停止调整");
                    break;
                case 1:
                    uidState.setText("等待 UID 显示组件");
                    break;
                default:
                    uidState.setText("UID 隐藏未启用");
            }
        } else
            uidState.setText("等待 UID 显示组件");
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("hide_uid", Settings.effective(p, "hide_uid", true));
    }

    @Override
    void apply(Context context, Cursor c) {
        NativeBridge.configureUid(flag(c, "hide_uid"));
    }

    @Override
    Bundle localCall(Context context, String method, String arg, Bundle extras) {
        if ("set_hide_uid".equals(method))
            return setFlag(context, "hide_uid", arg, false);
        return null;
    }
}
