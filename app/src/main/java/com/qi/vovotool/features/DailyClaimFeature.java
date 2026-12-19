package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.os.Bundle;
import android.os.SystemClock;
import android.widget.LinearLayout;
import android.widget.TextView;

final class DailyClaimFeature extends ShortcutFeature {
    static final FeatureState DAILY_STATE = new FeatureState("dailyState", 6, NativeBridge::dailyState);
    DailyClaimFeature() {
        super("daily", DAILY_STATE);
    }
    private TextView dailyState;
    private int lastDailyNoticeRequests, lastDailyNoticeStatus;
    private long lastDailyNoticeAt;
    private SharedPreferences prefs;

    @Override
    void build(FeatureUi ui) {
        prefs = ui.prefs;
        LinearLayout layout = ui.card(ui.portable);
        ui.toggle(layout, "随身领取日委奖励", "portable_daily", true);
        ui.shortcuts.add(ui, layout, "daily");
        ui.text(layout,
                "在冒险之证的「委托」页点击「领取奖励」，领取成功后自动关闭手册并展示奖励。关闭此功能可恢复协会"
                + "导航。",
                14);
        ui.text(layout, "触屏可直接使用。启用原生键鼠后，也可在大世界按快捷键领取。", 14);
        dailyState = ui.reportStatus(layout);
    }

    @Override
    void refresh(boolean fresh) {
        int[] daily = DAILY_STATE.get();
        if (fresh && daily.length == 6) {
            if (daily[1] == 0)
                dailyState.setText("随身日委领取未启用");
            else
                switch (daily[0]) {
                    case -7:
                        dailyState.setText("冒险之证按钮保持原样，仍可使用日委快捷键");
                        break;
                    case -6:
                        dailyState.setText("日委领取适配校验失败，本次未启用");
                        break;
                    case 1:
                        dailyState.setText("正在提交日委领取");
                        break;
                    case 2:
                        dailyState.setText("已调用原生领取，请查看游戏提示或确认界面");
                        break;
                    case 3:
                        dailyState.setText("已确认本次日委奖励领取");
                        break;
                    case 4:
                        dailyState.setText("本次日委奖励已领取，无需重复提交");
                        break;
                    case -1:
                        dailyState.setText("请回到大世界可操作状态后按 " + label(prefs));
                        break;
                    case -2:
                        dailyState.setText("日委模块尚未就绪，本次未执行");
                        break;
                    case -3:
                        dailyState.setText("未确认领取结果，请查看游戏提示；未自动重试");
                        break;
                    case -4:
                        dailyState.setText("操作过快，请稍后再试");
                        break;
                    case -5:
                        dailyState.setText("每日委托奖励尚不可领取，请检查委托进度和历练点");
                        break;
                    default:
                        dailyState.setText("日委领取已就绪 · " + label(prefs));
                }
        } else
            dailyState.setText("日委领取等待游戏连接");
    }

    @Override
    void apply(Context context, Cursor c) {
        NativeBridge.configureDaily(flag(c, "portable_daily"));
    }

    void notifyLocally(Bundle report, CaptureController controller) {
        showDailyNotice(report == null ? NativeBridge.dailyState() : report.getIntArray(DAILY_STATE.key), controller);
    }

    private void showDailyNotice(int[] value, CaptureController controller) {
        if (value.length != 6)
            return;
        boolean changed = value[2] != lastDailyNoticeRequests || value[0] != lastDailyNoticeStatus;
        lastDailyNoticeRequests = value[2];
        lastDailyNoticeStatus = value[0];
        if (!changed || value[2] == 0)
            return;
        String message;
        switch (value[0]) {
            case 4:
                message = "日委奖励已领取，无需重复提交";
                break;
            case -1:
                message = "请回到大世界可操作状态后领取日委";
                break;
            case -2:
                message = "日委模块尚未就绪，本次未执行";
                break;
            case -3:
                message = "未确认领取结果，请查看游戏提示；未自动重试";
                break;
            case -4:
                message = "操作过快，请稍后再试";
                break;
            case -5:
                message = "每日委托奖励尚不可领取，请检查委托进度和历练点";
                break;
            default:
                return;
        }
        long now = SystemClock.elapsedRealtime();
        if (now - lastDailyNoticeAt < 1500)
            return;
        lastDailyNoticeAt = now;
        controller.notice(message);
    }
    @Override
    boolean key(boolean down) {
        return NativeBridge.dailyKey(down);
    }
}
