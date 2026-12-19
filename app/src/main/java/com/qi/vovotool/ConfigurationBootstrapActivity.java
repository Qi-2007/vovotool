package com.qi.vovotool;

import android.app.Activity;
import android.os.Bundle;

/** Establishes the scoped configuration URI grant, then exits without displaying a window. */
public final class ConfigurationBootstrapActivity extends Activity {
    @Override public void onCreate(Bundle saved){
        super.onCreate(saved);
        String game=getIntent().getStringExtra("game");
        if(Settings.isGame(game)){
            android.content.SharedPreferences prefs=Settings.preferencesFor(this,game);
            boolean touchpad=prefs.getBoolean(Settings.TOUCHPAD_COMPAT,false);
            if(touchpad||Settings.reporting(prefs))Settings.grantGameAccess(this,game);
            if(touchpad)RootProxyService.reconcile(this);
        }
        finish();
        overridePendingTransition(0,0);
    }
}
