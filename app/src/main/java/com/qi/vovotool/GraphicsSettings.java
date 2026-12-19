package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.graphics.Color;
import android.util.DisplayMetrics;
import android.view.WindowManager;
import android.widget.*;

final class GraphicsSettings {
    static final String[] KEYS = {"graphics_enabled", "render_resolution", "render_width", "render_height",
            "target_fps", "system_fps_unlock", "effect_enhance", "veg_percent"};
    static final int[] FPS = {0, 30, 45, 60, 90, 120, 144, 165};
    static int[] screen(Context context) {
        DisplayMetrics m = new DisplayMetrics();
        ((WindowManager) context.getSystemService(Context.WINDOW_SERVICE))
                .getDefaultDisplay()
                .getRealMetrics(m);
        return new int[] {Math.max(m.widthPixels, m.heightPixels), Math.min(m.widthPixels, m.heightPixels)};
    }
    static void configure(Context context, Cursor c) {
        int[] n = screen(context);
        NativeBridge.configureGraphics(c.getInt(c.getColumnIndexOrThrow("graphics_enabled")) != 0,
                c.getInt(c.getColumnIndexOrThrow("render_resolution")) != 0,
                c.getInt(c.getColumnIndexOrThrow("render_width")),
                c.getInt(c.getColumnIndexOrThrow("render_height")), n[0], n[1],
                c.getInt(c.getColumnIndexOrThrow("target_fps")),
                c.getInt(c.getColumnIndexOrThrow("effect_enhance")) != 0,
                c.getInt(c.getColumnIndexOrThrow("veg_percent")),
                c.getInt(c.getColumnIndexOrThrow("render_path")));
    }
    static void load(Context context) {
        try (Cursor c = context.getContentResolver().query(Settings.URI, null, null, null, null)) {
            if (c != null && c.moveToFirst())
                configure(context, c);
        } catch (Exception error) {
            android.util.Log.w("vovotool", "Graphics startup configuration unavailable", error);
        }
    }
    static boolean validFps(int v) {
        for (int f : FPS)
            if (v == f)
                return true;
        return false;
    }
    static String validate(int w, int h, int nw, int nh, int fps, int vegetation, boolean resolution) {
        if (!validFps(fps) || vegetation < 10 || vegetation > 100)
            return "帧率或植被距离不在支持范围";
        if (resolution && (w < 1280 || h < 720 || w > nw || h > nh || w % 4 != 0 || h % 4 != 0))
            return "分辨率须为 4 的倍数，至少 1280×720，且不超过屏幕原生尺寸";
        if (resolution && Math.abs(((float) w / h) / ((float) nw / nh) - 1) > .1f)
            return "分辨率比例偏离屏幕原生比例超过 10%";
        return null;
    }
    static TextView label(Context c, LinearLayout parent, String value, int size) {
        TextView t = new TextView(c);
        t.setText(value);
        t.setTextColor(Color.WHITE);
        t.setTextSize(size);
        int inset = Math.round(8 * c.getResources().getDisplayMetrics().density);
        t.setPadding(0, inset, 0, inset);
        parent.addView(t);
        return t;
    }
    static Switch toggle(Context c, LinearLayout parent, String title, boolean checked) {
        Switch s = new Switch(c);
        s.setText(title);
        s.setTextColor(Color.WHITE);
        s.setChecked(checked);
        parent.addView(s);
        return s;
    }
    static EditText integer(Context c, LinearLayout parent, String title, int value) {
        label(c, parent, title, 16);
        EditText e = new EditText(c);
        e.setInputType(2);
        e.setTextColor(Color.WHITE);
        e.setText(Integer.toString(value));
        parent.addView(e);
        return e;
    }
    static TextView add(Context c, LinearLayout root, SharedPreferences p, MaterialUi ui) {
        LinearLayout parent = ui.card(root);
        int[] n = screen(c);
        label(c, parent, "图形设置", 22);
        label(c, parent,
                "设置修改后需重启原神以应用。分辨率修改及特效增强需要 Vulkan 渲染。屏幕原生：" + n[0] + "×"
                        + n[1],
                14);
        Switch active = toggle(c, parent, "启用自定义图形设置", p.getBoolean("graphics_enabled", false));
        ResolutionFeature.Controls dimensions = new ResolutionFeature.Controls(c, p, root, ui, n);
        Switch resolution = dimensions.resolution;
        EditText width = dimensions.width, height = dimensions.height;
        FrameRateFeature.Controls frameRate = new FrameRateFeature.Controls(c, p, root, ui);
        Spinner fps = frameRate.fps;
        Switch systemUnlock = new SystemFpsFeature.Controls(c, p, frameRate.parent, fps).systemUnlock;
        Switch effects = new EffectsFeature.Controls(c, p, root, ui).effects;
        SeekBar veg = new VegetationFeature.Controls(c, p, root, ui).veg;
        parent = ui.card(root);
        label(c, parent, "保存与应用", 20);
        TextView status = label(c, parent, "图形设置等待游戏连接", 14);
        Button save = new Button(c);
        save.setText("保存图形设置");
        parent.addView(save);
        save.setOnClickListener(v -> {
            try {
                int w = Integer.parseInt(width.getText().toString().trim()),
                    h = Integer.parseInt(height.getText().toString().trim()),
                    f = FPS[fps.getSelectedItemPosition()], g = 10 + veg.getProgress() * 5;
                String error = validate(w, h, n[0], n[1], f, g, resolution.isChecked());
                if (error != null) {
                    Toast.makeText(c, error, Toast.LENGTH_LONG).show();
                    return;
                }
                p.edit().putBoolean("graphics_enabled", active.isChecked())
                        .putBoolean("render_resolution", resolution.isChecked())
                        .putInt("render_width", w)
                        .putInt("render_height", h)
                        .putInt("target_fps", f)
                        .putBoolean("system_fps_unlock", systemUnlock.isChecked() && HyperOs.detected())
                        .putBoolean("effect_enhance", effects.isChecked())
                        .putInt("veg_percent", g)
                        .apply();
                Toast.makeText(c, "图形设置已保存，下次启动原神自动应用", Toast.LENGTH_LONG).show();
            } catch (NumberFormatException e) {
                Toast.makeText(c, "请输入整数宽高", Toast.LENGTH_SHORT).show();
            }
        });
        Button reset = new Button(c);
        reset.setText("恢复游戏原值");
        parent.addView(reset);
        reset.setOnClickListener(v -> {
            SharedPreferences.Editor editor = p.edit();
            for (String key : KEYS) editor.remove(key);
            editor.apply();
            active.setChecked(false);
            resolution.setChecked(false);
            effects.setChecked(false);
            fps.setSelection(0);
            veg.setProgress(18);
            systemUnlock.setChecked(false);
            width.setText(Integer.toString(n[0] & ~3));
            height.setText(Integer.toString(n[1] & ~3));
            Toast.makeText(c, "已恢复默认，下次启动原神生效", Toast.LENGTH_LONG).show();
        });
        return status;
    }
    static String status(int[] s, int[] render, int[] systemFps, boolean unlock, boolean fresh) {
        if (!fresh || s.length != 21)
            return "图形设置等待游戏连接";
        String pending = s[4] != 0 ? " · 新设置待重启生效" : "";
        if (s[0] < 0)
            return "图形设置部分未生效（状态 " + s[0] + "）" + pending + systemStatus(systemFps, unlock);
        if (s[3] == 0)
            return "本次进程跟随游戏图形设置" + pending + systemStatus(systemFps, unlock);
        String output = s[6] > 0 ? s[6] + "×" + s[7] : "等待渲染资源";
        String scene = ""; // Managed RT size alone does not establish scene raster resolution.
        String readback = render.length == 12 && render[11] > 0 ? " · 检测到图像读回区域越界" : "";
        return scene + "输出缓冲：" + output + " · 帧率上限 " + (s[8] > 0 ? Integer.toString(s[8]) : "跟随游戏")
                + " · 距离 " + s[17] + "%" + pending + readback + systemStatus(systemFps, unlock);
    }
    private static String systemStatus(int[] systemFps, boolean unlock) {
        if (!unlock || !HyperOs.detected())
            return "";
        if (systemFps.length != 4)
            return " · 系统帧率：未收到 HyperOS 上报";
        if (systemFps[0] < 0)
            return " · 系统帧率：Hook 未加载";
        if (systemFps[1] > SystemFpsPolicy.MINIMUM)
            return " · 系统帧率：策略 " + systemFps[1] + " FPS";
        return " · 系统帧率：等待系统策略";
    }
}
