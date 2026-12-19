package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.os.Bundle;
import android.widget.LinearLayout;
import android.widget.TextView;

final class TeamLoadingFeature extends Feature {
    static final FeatureState TEAM_LOADING_STATE =
            new FeatureState("teamLoadingState", 7, NativeBridge::teamLoadingState);
    TeamLoadingFeature() {
        super(TEAM_LOADING_STATE);
    }
    private TextView teamLoadingState;

    @Override
    void build(FeatureUi ui) {
        LinearLayout layout = ui.card(ui.other);
        ui.toggle(layout, "取消打开队伍配置的读条", "skip_team_loading", true);
        ui.text(layout, "仅在页面就绪后跳过读条，保留游戏原本的开启限制。", 14);
        teamLoadingState = ui.text(layout, "队伍读条功能等待游戏连接", 14);
    }

    @Override
    void refresh(boolean fresh) {
        int[] team = TEAM_LOADING_STATE.get();
        if (fresh && team.length == 7) {
            if (team[0] < 0)
                teamLoadingState.setText("队伍读条功能加载失败 · " + team[0]);
            else if (team[1] == 0)
                teamLoadingState.setText("队伍读条保持原样");
            else if (team[0] == 1)
                teamLoadingState.setText("队伍读条已就绪 · 已跳过 " + team[3] + " 次");
            else
                teamLoadingState.setText("队伍读条功能等待加载");
        } else
            teamLoadingState.setText("队伍读条功能等待游戏连接");
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        config.put("skip_team_loading", Settings.effective(p, "skip_team_loading", true));
    }

    @Override
    void apply(Context context, Cursor c) {
        NativeBridge.configureTeamLoading(flag(c, "skip_team_loading"));
    }

    @Override
    Bundle localCall(Context context, String method, String arg, Bundle extras) {
        if ("set_skip_team_loading".equals(method))
            return setFlag(context, "skip_team_loading", arg, true);
        return null;
    }
}
