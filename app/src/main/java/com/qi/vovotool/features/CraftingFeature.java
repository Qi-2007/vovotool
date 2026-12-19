package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.widget.LinearLayout;
import android.widget.TextView;

final class CraftingFeature extends ShortcutFeature {
    static final FeatureState CRAFT_STATE = new FeatureState("craftState", 6, NativeBridge::craftState);
    CraftingFeature() {
        super("craft", CRAFT_STATE);
    }
    private TextView craftState;
    private SharedPreferences prefs;

    @Override
    void build(FeatureUi ui) {
        prefs = ui.prefs;
        LinearLayout layout = ui.card(ui.portable);
        ui.toggle(layout, "随身合成台", "portable_craft", true);
        ui.shortcuts.add(ui, layout, "craft");
        ui.text(layout, "点击大地图顶部的浓缩树脂图标或数量即可打开合成台。关闭此功能可恢复原来的物品提示。", 14);
        ui.text(layout, "触屏可直接使用。启用原生键鼠后，也可在大世界按快捷键打开合成台。", 14);
        craftState = ui.reportStatus(layout);
    }

    @Override
    void refresh(boolean fresh) {
        int[] craft = CRAFT_STATE.get();
        if (fresh && craft.length == 6) {
            if (craft[1] == 0)
                craftState.setText("随身合成台未启用");
            else
                switch (craft[0]) {
                    case -7:
                        craftState.setText("地图浓缩树脂按钮保持原样，仍可使用合成台快捷键");
                        break;
                    case -6:
                        craftState.setText("随身合成台适配校验失败，本次未启用");
                        break;
                    case 1:
                    case 2:
                        craftState.setText("正在打开合成界面");
                        break;
                    case 3:
                        craftState.setText("上次已成功打开合成界面");
                        break;
                    case -1:
                        craftState.setText("请回到大世界可操作状态后按 " + label(prefs));
                        break;
                    case -2:
                        craftState.setText("游戏未接受合成界面请求");
                        break;
                    case -3:
                        craftState.setText("等待合成界面超时");
                        break;
                    default:
                        craftState.setText("随身合成台已就绪 · " + label(prefs));
                }
        } else
            craftState.setText("随身合成台等待游戏连接");
    }

    @Override
    void apply(Context context, Cursor c) {
        NativeBridge.configureCraft(flag(c, "portable_craft"));
    }

    @Override
    boolean key(boolean down) {
        return NativeBridge.craftKey(down);
    }
}
