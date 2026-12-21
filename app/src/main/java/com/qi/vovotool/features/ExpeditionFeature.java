package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.widget.LinearLayout;
import android.widget.TextView;

final class ExpeditionFeature extends ShortcutFeature {
    static final FeatureState EXPEDITION_STATE =
            new FeatureState("expeditionState", 6, NativeBridge::expeditionState);
    ExpeditionFeature() {
        super("expedition", EXPEDITION_STATE);
    }
    private TextView expeditionState;
    private SharedPreferences prefs;

    @Override
    void build(FeatureUi ui) {
        prefs = ui.prefs;
        LinearLayout layout = ui.card(ui.portable);
        ui.toggle(layout, "随身探索派遣", "portable_expedition", true);
        ui.shortcuts.add(ui, layout, "expedition");
        ui.text(layout, "点击大地图左侧的「探索派遣奖励」即可打开探索派遣页面。关闭此功能可恢复原来的地图导航。", 14);
        ui.text(layout, "触屏可直接使用。启用原生键鼠后，也可在大世界按快捷键打开探索派遣页面。", 14);
        expeditionState = ui.reportStatus(layout);
    }

    @Override
    void refresh(boolean fresh) {
        int[] expedition = EXPEDITION_STATE.get();
        if (fresh && expedition.length == 6) {
            if (expedition[1] == 0)
                expeditionState.setText("随身探索派遣未启用");
            else
                switch (expedition[0]) {
                    case -7:
                        expeditionState.setText("地图派遣奖励提示保持原样，仍可使用探索派遣快捷键");
                        break;
                    case -6:
                        expeditionState.setText("探索派遣适配校验失败，本次未启用");
                        break;
                    case 1:
                    case 2:
                        expeditionState.setText("正在打开探索派遣界面");
                        break;
                    case 3:
                        expeditionState.setText("上次已成功打开探索派遣界面");
                        break;
                    case -1:
                        expeditionState.setText("请回到大世界可操作状态后按 " + label(prefs));
                        break;
                    case -2:
                        expeditionState.setText("游戏未接受探索派遣请求");
                        break;
                    case -3:
                        expeditionState.setText("等待探索派遣界面超时");
                        break;
                    default:
                        expeditionState.setText("探索派遣已就绪 · " + label(prefs));
                }
        } else
            expeditionState.setText("探索派遣等待游戏连接");
    }

    @Override
    void apply(Context context, Cursor c) {
        NativeBridge.configureExpedition(flag(c, "portable_expedition"));
    }

    @Override void focusLost() { /* Retain the held dispatch key until its release. */ }
    @Override
    boolean key(boolean down) {
        return NativeBridge.expeditionKey(down);
    }
}
