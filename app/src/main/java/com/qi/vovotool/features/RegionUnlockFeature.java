package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.os.Bundle;
import android.os.SystemClock;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;

final class RegionUnlockFeature extends Feature {
    static final FeatureState REGION_UNLOCK_STATE =
            new FeatureState("regionUnlockState", 5, NativeBridge::regionUnlockState);
    RegionUnlockFeature() {
        super(REGION_UNLOCK_STATE);
    }
    private Button regionUnlockButton;
    private TextView regionUnlockState;
    private long regionUnlockSubmittedAt;
    private int regionUnlockPreviousRequests;
    private SharedPreferences prefs;

    @Override
    void build(FeatureUi ui) {
        MainActivity activity = ui.activity;
        prefs = ui.prefs;
        LinearLayout layout = ui.card(ui.experimental);
        ui.text(layout, "红圈解锁", 22);
        ui.text(layout, "解除新手限制（47）、大世界限制（48）及至冬区域限制（7058）。", 14);
        regionUnlockButton = ui.button(layout, "解锁红圈", v -> {
            Bundle result = activity.getContentResolver().call(Settings.URI, "unlock_regions", null, null);
            if (result != null && result.getBoolean("accepted", false)) {
                regionUnlockSubmittedAt = android.os.SystemClock.elapsedRealtime();
                int[] previous = REGION_UNLOCK_STATE.get();
                regionUnlockPreviousRequests = previous.length == 5 ? previous[1] : 0;
                regionUnlockButton.setEnabled(false);
                regionUnlockState.setText("已提交，请返回原神");
                Toast.makeText(activity, "已提交，请返回原神", Toast.LENGTH_SHORT).show();
            } else
                Toast.makeText(activity, "请先连接原神并开启操控主开关", Toast.LENGTH_SHORT).show();
        });
        ui.text(layout, "对当前游戏执行一次，重新登录后可再次使用。", 14);
        regionUnlockState = ui.text(layout, "红圈解锁等待游戏连接", 14);
    }

    @Override
    void refresh(boolean fresh) {
        int[] value = REGION_UNLOCK_STATE.get();
        boolean waiting =
                regionUnlockSubmittedAt > 0 && (value.length != 5 || value[1] <= regionUnlockPreviousRequests);
        if (!waiting)
            regionUnlockSubmittedAt = 0;
        if (waiting && android.os.SystemClock.elapsedRealtime() - regionUnlockSubmittedAt < 60000) {
            regionUnlockButton.setEnabled(false);
            regionUnlockState.setText("已提交，请返回原神");
            return;
        }
        boolean connected = fresh && value.length == 5;
        regionUnlockButton.setEnabled(connected && value[0] != 1 && prefs.getBoolean("enabled", true)
                && DeveloperMode.allowed(Settings.developerLevel(prefs), "unlock_regions"));
        if (waiting) {
            regionUnlockState.setText("请求已过期，请返回原神后重试");
            return;
        }
        if (!connected) {
            regionUnlockState.setText("红圈解锁等待游戏连接");
            return;
        }
        switch (value[0]) {
            case 1:
                regionUnlockState.setText("等待游戏加载，请返回原神");
                break;
            case 2:
                regionUnlockState.setText("已解锁 · 47、48、7058 均已开启");
                break;
            case -1:
                regionUnlockState.setText("红圈解锁版本校验未通过");
                break;
            case -2:
            case -3:
                regionUnlockState.setText("未确认全部解锁，请返回原神后重试");
                break;
            case -4:
                regionUnlockState.setText("请求已取消");
                break;
            case -5:
                regionUnlockState.setText("请求已过期，请返回原神后重试");
                break;
            default:
                regionUnlockState.setText("红圈解锁已就绪");
        }
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        boolean selected = config.selected;
        if (selected
                && (!DeveloperMode.allowed(Settings.developerLevel(p), "unlock_regions")
                        || !p.getBoolean("enabled", true)))
            regionUnlockToken = 0;
        long token = regionUnlockToken;
        config.put("developer_level", Settings.developerLevel(p));
        config.put("region_unlock_token",
                selected && DeveloperMode.allowed(Settings.developerLevel(p), "unlock_regions")
                                && SystemClock.elapsedRealtime() - token < 60000
                        ? token
                        : 0L);
    }

    @Override
    void apply(Context context, Cursor c) {
        NativeBridge.configureRegionUnlock(
                c.getInt(c.getColumnIndexOrThrow("developer_level")) > 1 && flag(c, "enabled"),
                c.getLong(c.getColumnIndexOrThrow("region_unlock_token")));
    }

    private volatile long regionUnlockToken;

    @Override
    void clear() {
        regionUnlockToken = 0;
    }

    @Override
    Bundle localCall(Context context, String method, String arg, Bundle extras) {
        if ("unlock_regions".equals(method)) {
            SharedPreferences p = Settings.preferences(context);
            Bundle result = new Bundle();
            boolean allowed = DeveloperMode.allowed(Settings.developerLevel(p), "unlock_regions")
                    && p.getBoolean("enabled", true);
            boolean connected = System.currentTimeMillis() - ConfigProvider.lastReport < 4000
                    && REGION_UNLOCK_STATE.get().length == 5;
            if (allowed && connected) {
                regionUnlockToken = Math.max(regionUnlockToken + 1, android.os.SystemClock.elapsedRealtime());
                result.putBoolean("accepted", true);
            }
            return result;
        }
        return null;
    }
}
