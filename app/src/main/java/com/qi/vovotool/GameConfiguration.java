package com.qi.vovotool;

import android.content.Context;
import android.database.Cursor;

/** One configuration path for initial game startup and subsequent live updates. */
final class GameConfiguration {
    private GameConfiguration() {}
    static void load(Context context){
        try(Cursor c=context.getContentResolver().query(Settings.URI,null,null,null,null)){
            if(c!=null&&c.moveToFirst())apply(context,c);
            else Settings.requestConfigurationWakeup(context);
        }catch(Exception error){Settings.requestConfigurationWakeup(context);android.util.Log.w("vovotool","Startup configuration unavailable; will retry on game resume",error);}
    }
    static void apply(Context context,Cursor c){
        NativeBridge.configureRegionUnlock(c.getInt(c.getColumnIndexOrThrow("developer_level"))>1&&flag(c,"enabled"),
            c.getLong(c.getColumnIndexOrThrow("region_unlock_token")));
        NativeBridge.configure(flag(c,"enabled"),c.getFloat(c.getColumnIndexOrThrow("mouse_scale")),flag(c,"capture"),
            c.getInt(c.getColumnIndexOrThrow("proxy_port")),c.getString(c.getColumnIndexOrThrow("proxy_token")),c.getFloat(c.getColumnIndexOrThrow("touchpad_gain")));
        NativeBridge.configureAvatarSwitch(flag(c,"no_avatar_switch_cd"));
        NativeBridge.configureAvatarFade(flag(c,"disable_character_fade"));
        NativeBridge.configureTeamLoading(flag(c,"skip_team_loading"));
        NativeBridge.configureTeleport(flag(c,"skip_teleport_animation"));
        NativeBridge.configureUid(flag(c,"hide_uid"));
        NativeBridge.configureFocusGuard(flag(c,"focus_guard"));
        NativeBridge.configureCraft(flag(c,"portable_craft"));
        NativeBridge.configureDaily(flag(c,"portable_daily"));
        NativeBridge.configureExpedition(flag(c,"portable_expedition"));
        NativeBridge.configureFov(flag(c,"fov_enabled"),c.getFloat(c.getColumnIndexOrThrow("fov_value")),flag(c,"fov_preserve_aim"));
        NativeBridge.configureBurstAnimation(flag(c,"disable_burst_anim"));
        NativeBridge.configureFog(flag(c,"disable_fog"));
        GraphicsSettings.configure(context,c);
        applyPickup(c);
    }
    // Configuration is polled once a second. Only rebuild the native set on a change.
    private static int previousMask,previousList;
    private static String previousNames="";
    private static synchronized void applyPickup(Cursor c){
        int mask=c.getInt(c.getColumnIndexOrThrow("pickup_mask"));
        int list=c.getInt(c.getColumnIndexOrThrow("pickup_list"));
        String names=c.getString(c.getColumnIndexOrThrow("pickup_names"));
        if(mask==previousMask&&list==previousList&&previousNames.equals(names))return;
        NativeBridge.configurePickup(PickupRules.allowed(mask,list,names));
        previousMask=mask;
        previousList=list;
        previousNames=names;
    }
    private static boolean flag(Cursor c,String key){return c.getInt(c.getColumnIndexOrThrow(key))!=0;}
}
