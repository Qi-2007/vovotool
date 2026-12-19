package com.qi.vovotool;

import android.app.Dialog;
import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.graphics.Color;
import android.view.Gravity;
import android.view.Window;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Switch;
import android.widget.TextView;

final class AutoPickupFeature extends Feature {
    static final FeatureState PICKUP_STATE = new FeatureState("pickupState", 3, NativeBridge::pickupState);
    AutoPickupFeature() {
        super(PICKUP_STATE);
    }
    private Dialog pickupDialog;
    private Button pickupCategories, pickupList;
    private TextView pickupState;
    private MainActivity activity;
    private MaterialUi ui;
    private SharedPreferences prefs;

    @Override
    void build(FeatureUi ui) {
        prefs = ui.prefs;
        activity = ui.activity;
        this.ui = ui.style;
        addPickupCard(ui.card(ui.other));
    }

    @Override
    void refresh(boolean fresh) {
        refreshPickup(fresh);
    }

    @Override
    void write(FeatureConfig config) {
        SharedPreferences p = config.prefs;
        int pickupList = PickupRules.selected(p.getInt("pickup_list", 0));
        int pickupMask =
                Settings.effective(p, "auto_pickup", false) ? p.getInt("pickup_mask", PickupRules.ALL) : 0;
        config.put("pickup_mask", pickupMask);
        config.put("pickup_list", pickupList);
        config.put("pickup_names", pickupMask == 0 ? "" : p.getString(PickupRules.listKey(pickupList), ""));
    }

    @Override
    void apply(Context context, Cursor c) {
        applyPickup(c);
    }

    private void addPickupCard(LinearLayout layout) {
        Switch toggle = new Switch(activity);
        toggle.setText("自动拾取");
        toggle.setChecked(prefs.getBoolean("auto_pickup", false));
        toggle.setOnCheckedChangeListener(
                (v, checked) -> prefs.edit().putBoolean("auto_pickup", checked).apply());
        layout.addView(toggle);
        pickupCategories = activity.button(layout, "", v -> choosePickupCategories());
        pickupList = activity.button(layout, "", v -> choosePickupList());
        activity.text(layout, "仅拾取主界面列表中能识别的物品。游戏文字需设为简体中文。", 14);
        pickupState = activity.text(layout, "", 14);
        updatePickupButtons();
    }
    private void updatePickupButtons() {
        int mask = prefs.getInt("pickup_mask", PickupRules.ALL);
        pickupCategories.setText("拾取分类 · " + Integer.bitCount(mask & PickupRules.ALL) + " / "
                + PickupRules.CATEGORIES.length);
        int list = PickupRules.selected(prefs.getInt("pickup_list", 0));
        pickupList.setText("拾取名单 · " + PickupRules.LISTS[list]);
    }
    private void showPickupDialog(String title, LinearLayout body, String action, Runnable save) {
        Dialog dialog = new Dialog(activity);
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
        ScrollView scroll = new ScrollView(activity);
        LinearLayout root = activity.column();
        scroll.addView(root);
        LinearLayout panel = activity.card(root);
        ((LinearLayout.LayoutParams) panel.getLayoutParams()).bottomMargin = 0;
        activity.text(panel, title, 20);
        panel.addView(body);
        LinearLayout actions = new LinearLayout(activity);
        panel.addView(actions);
        Button cancel = activity.button(actions, "取消", v -> dialog.dismiss());
        Button confirm = activity.button(actions, action, v -> {
            save.run();
            updatePickupButtons();
            dialog.dismiss();
        });
        cancel.setLayoutParams(new LinearLayout.LayoutParams(0, -2, 1));
        confirm.setLayoutParams(new LinearLayout.LayoutParams(0, -2, 1));
        ui.styleTree(panel);
        cancel.setBackground(ui.feedback(Color.TRANSPARENT, 24));
        dialog.setContentView(scroll);
        Window window = dialog.getWindow();
        window.setBackgroundDrawableResource(android.R.color.transparent);
        window.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        int width =
                Math.min(activity.dp(420), activity.getWindow().getDecorView().getWidth() - activity.dp(48));
        window.setLayout(width, WindowManager.LayoutParams.WRAP_CONTENT);
        dialog.setOnDismissListener(d -> {
            if (pickupDialog == dialog)
                pickupDialog = null;
        });
        pickupDialog = dialog;
        dialog.show();
    }
    private void choosePickupCategories() {
        int mask = prefs.getInt("pickup_mask", PickupRules.ALL);
        LinearLayout body = activity.column();
        Switch[] switches = new Switch[PickupRules.CATEGORIES.length];
        for (int i = 0; i < switches.length; i++) {
            Switch item = new Switch(activity);
            item.setText(PickupRules.CATEGORIES[i]);
            item.setChecked((mask & (1 << i)) != 0);
            body.addView(item);
            switches[i] = item;
        }
        showPickupDialog("拾取分类", body, "保存", () -> {
            int next = 0;
            for (int i = 0; i < switches.length; i++)
                if (switches[i].isChecked())
                    next |= 1 << i;
            prefs.edit().putInt("pickup_mask", next).apply();
        });
    }
    private void choosePickupList() {
        LinearLayout body = activity.column();
        String[] drafts = new String[PickupRules.LISTS.length];
        for (int i = 0; i < drafts.length; i++) drafts[i] = prefs.getString(PickupRules.listKey(i), "");
        EditText input = new EditText(activity);
        input.setHint("例如  史莱姆凝液 甜甜花 鳗肉");
        input.setHintTextColor(ui.muted);
        input.setMinLines(3);
        input.setMaxLines(7);
        input.setGravity(Gravity.TOP | Gravity.START);
        input.setFilters(new android.text.InputFilter[] {new android.text.InputFilter.LengthFilter(8192)});
        class Editor implements CategoryTabs.OnSelect {
            int index = PickupRules.selected(prefs.getInt("pickup_list", 0));
            final CategoryTabs tabs = new CategoryTabs(activity, ui, PickupRules.LISTS, this);
            final TextView hint;
            Editor() {
                body.addView(tabs);
                hint = activity.text(body, "", 14);
                body.addView(input);
                activity.text(body, "用空格或换行分隔完整物品名。仅保存并启用当前名单。", 14);
                load();
            }
            private void load() {
                hint.setText(index == PickupRules.WHITE ? "只拾取名单内的物品，留空则不拾取。"
                                                        : "跳过名单内的物品，留空则按分类拾取。");
                input.setContentDescription(PickupRules.LISTS[index] + "物品名");
                input.setText(drafts[index]);
            }
            public void select(int next) {
                tabs.select(next, true);
                if (next == index)
                    return;
                drafts[index] = input.getText().toString();
                index = next;
                load();
            }
            void save() {
                prefs.edit()
                        .putString(PickupRules.listKey(index), input.getText().toString().trim())
                        .putInt("pickup_list", index)
                        .apply();
            }
        }
        Editor editor = new Editor();
        showPickupDialog("拾取名单", body, "保存并使用", editor::save);
        editor.tabs.select(editor.index, false);
    }
    private void refreshPickup(boolean fresh) {
        int[] info = PICKUP_STATE.get();
        int[] input = PcInputFeature.STATE.get();
        if (!Settings.effective(prefs, "auto_pickup", false))
            pickupState.setText("自动拾取已关闭");
        else if (!fresh || info.length != 3)
            pickupState.setText("自动拾取等待游戏连接");
        else if (info[0] < 0)
            pickupState.setText("自动拾取适配失败，本次已停用");
        else if (info[0] == 0 || input.length == 0 || input[0] < 1)
            pickupState.setText("等待游戏输入模块就绪");
        else if (info[1] == 0)
            pickupState.setText("当前没有匹配物品，请检查分类和名单");
        else
            pickupState.setText("匹配 " + info[1] + " 个名称 · 本次已尝试拾取 " + info[2] + " 次");
    }

    @Override
    void pause() {
        if (pickupDialog != null)
            pickupDialog.dismiss();
    }

    // Configuration is polled once a second. Only rebuild the native set on a change.
    private static int previousMask, previousList;
    private static String previousNames = "";
    private static synchronized void applyPickup(Cursor c) {
        int mask = c.getInt(c.getColumnIndexOrThrow("pickup_mask"));
        int list = c.getInt(c.getColumnIndexOrThrow("pickup_list"));
        String names = c.getString(c.getColumnIndexOrThrow("pickup_names"));
        if (mask == previousMask && list == previousList && previousNames.equals(names))
            return;
        NativeBridge.configurePickup(PickupRules.allowed(mask, list, names));
        previousMask = mask;
        previousList = list;
        previousNames = names;
    }
}
