package com.qi.vovotool;

import android.content.Context;
import android.content.SharedPreferences;
import android.database.Cursor;
import android.os.Bundle;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/** Each owner gets its own feature instances. Only validated diagnostics cross owners. */
final class FeatureRegistry {
    private final List<Feature> features = new ArrayList<>();
    private final Map<String, FeatureState> states = new LinkedHashMap<>();
    final List<ShortcutFeature> shortcuts = new ArrayList<>();

    final DailyClaimFeature daily = new DailyClaimFeature();
    final FocusGuardFeature focus = new FocusGuardFeature();
    final PointerCaptureFeature pointer = new PointerCaptureFeature();

    FeatureRegistry() {
        register(new PcInputFeature());
        register(pointer);
        register(new UidVisibilityFeature());
        register(new QrLoginFeature());
        register(new CraftingFeature());
        register(daily);
        register(new ExpeditionFeature());
        register(new TeamLoadingFeature());
        register(new TeleportAnimationFeature());
        register(new ClockSpeedupFeature());
        register(new AvatarFadeFeature());
        register(new DamageTextFeature());
        register(new UnderwaterMaskFeature());
        register(new CameraCollisionFeature());
        register(new ClimbRecenterFeature());
        register(new AutoPickupFeature());
        register(new FovFeature());
        register(new EventCameraFeature());
        register(new FogFeature());
        register(new LookSensitivityFeature());
        register(new GraphicsFeature());
        register(new TouchpadFeature());
        register(focus);
        register(new RenderProbeFeature());
        register(new PhotoFeature());
        register(new TouchLookFeature());
        register(new MapMouseFeature());
        register(new ResolutionFeature());
        register(new FrameRateFeature());
        register(new SystemFpsFeature());
        register(new EffectsFeature());
        register(new VegetationFeature());
        EditionFeatures.register(this);
    }

    void register(Feature feature) {
        for (FeatureState state : feature.states) {
            if (states.putIfAbsent(state.key, state) != null)
                throw new IllegalArgumentException("Duplicate state " + state.key);
        }
        if (feature instanceof ShortcutFeature)
            shortcuts.add((ShortcutFeature) feature);
        features.add(feature);
    }

    void build(FeatureUi ui) {
        for (Feature feature : features) feature.build(ui);
    }

    void resume() {
        for (Feature feature : features) feature.resume();
    }

    void refresh(boolean fresh) {
        for (Feature feature : features) feature.refresh(fresh);
    }

    void pause() {
        for (Feature feature : features) feature.pause();
    }

    GameConfig config(SharedPreferences prefs, String game) {
        FeatureConfig row = new FeatureConfig(prefs, game);
        for (Feature feature : features) feature.write(row);
        return row.snapshot();
    }

    void commands(SharedPreferences prefs, Bundle result) {
        for (Feature feature : features) feature.commands(prefs, result);
    }

    static void loadInitial(Context context) {
        GameConfig config = RemoteSettings.get(context.getPackageName());
        if (config == null) {
            android.util.Log.w("vovotool", "No remote configuration yet. Open the module to sync settings.");
            return;
        }
        try (Cursor cursor = config.cursor(Bundle.EMPTY)) {
            if (cursor.moveToFirst()) new FeatureRegistry().apply(context, cursor, Bundle.EMPTY);
        } catch (RuntimeException error) {
            android.util.Log.w("vovotool", "Unable to apply initial settings", error);
        }
    }

    void apply(Context context, Cursor cursor, Bundle commands) {
        for (ShortcutFeature shortcut : shortcuts) shortcut.readShortcut(cursor);
        for (Feature feature : features) {
            feature.apply(context, cursor);
            feature.applyCommands(cursor, commands);
        }
    }

    Bundle collect(Cursor cursor, CaptureController controller) {
        Bundle report = new Bundle();
        for (Feature feature : features) feature.beforeReport(cursor);
        for (FeatureState state : states.values()) state.collect(report);
        for (Feature feature : features) feature.poll(cursor, report, controller);
        return report;
    }

    Bundle localCall(Context context, String method, String arg, Bundle extras) {
        for (Feature feature : features) {
            Bundle result = feature.localCall(context, method, arg, extras);
            if (result != null)
                return result;
        }
        return null;
    }

    void accept(Bundle report) {
        for (FeatureState state : states.values()) state.accept(report);
        for (Feature feature : features) feature.accept(report);
    }

    void diagnostics(Bundle result) {
        for (FeatureState state : states.values()) result.putIntArray(state.key, state.get());
    }

    void clear() {
        for (FeatureState state : states.values()) state.clear();
        for (Feature feature : features) feature.clear();
    }
}
