package com.qi.vovotool;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.res.Configuration;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.text.InputType;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Switch;
import android.widget.TextView;
import android.widget.Toast;

public final class MainActivity extends Activity {
    private LinearLayout homePage,managePage,aboutPage;
    private FloatingNavigation navigation;
    private boolean navigationReady;
    private final LinearLayout[] categories=new LinearLayout[5];
    private CategoryTabs categoryTabs;
    private SwipePages pages,categoryPages;
    private int selectedPage,selectedCategory;
    private MaterialUi ui;
    private DeveloperMode developerMode;
    private android.app.AlertDialog developerDialog;
    private final Handler handler=new Handler(Looper.getMainLooper());
    private final FeatureRegistry features = new FeatureRegistry();
    private FeatureUi featureUi;
    private Switch reportSwitch;
    private SharedPreferences prefs;
    private String activeGame;
    private RegionTabs regionTabs;
    private TextView adapterText;
    private TextView syncWarning;
    int dp(int value){return (int)(getResources().getDisplayMetrics().density*value+.5f);}
    TextView text(LinearLayout parent,String value,int size){TextView t=new TextView(this);t.setText(value);t.setTextSize(size);t.setTextColor(ui.ink);t.setPadding(0,dp(8),0,dp(8));parent.addView(t);return t;}
    Button button(LinearLayout parent,String title,View.OnClickListener action){Button b=new Button(this);b.setText(title);b.setOnClickListener(action);parent.addView(b,new LinearLayout.LayoutParams(-1,dp(54)));return b;}
    EditText number(LinearLayout parent,String title,float value){text(parent,title,17);EditText e=new EditText(this);e.setText(Float.toString(value));e.setTextColor(ui.ink);e.setInputType(InputType.TYPE_CLASS_NUMBER|InputType.TYPE_NUMBER_FLAG_DECIMAL);parent.addView(e);return e;}
    @Override public void onCreate(Bundle saved){
        super.onCreate(saved);
        // 国服没装则自动切到国际服；选择持久化，管理页随之加载对应配置。
        boolean cnInstalled=getPackageManager().getLaunchIntentForPackage(Settings.GAME)!=null;
        boolean osInstalled=getPackageManager().getLaunchIntentForPackage(Settings.GAME_OS)!=null;
        activeGame=Settings.activeGame(this);
        if(Settings.GAME.equals(activeGame)&&!cnInstalled&&osInstalled){Settings.setActiveGame(this,Settings.GAME_OS);activeGame=Settings.GAME_OS;}
        if(Settings.GAME_OS.equals(activeGame)&&!osInstalled&&cnInstalled){Settings.setActiveGame(this,Settings.GAME);activeGame=Settings.GAME;}
        prefs=Settings.preferences(this);
        developerMode=new DeveloperMode(Settings.developerLevel(prefs));
        ui=new MaterialUi(this);
        buildShell();
        LinearLayout regionCard=card(homePage);
        buildRegionSelector(regionCard,cnInstalled,osInstalled);
        syncWarning=text(regionCard,"",14);
        syncWarning.setVisibility(View.GONE);
        LinearLayout layout=card(homePage);
        featureUi = new FeatureUi(this, prefs, ui, categories, layout);
        text(layout,"在 LSPosed 中启用本模块，作用域勾选「原神」。",14);
        button(layout,"打开原神",v->openGame());
        LinearLayout intro=card(homePage);
        text(intro,"让操作更顺手",22);
        text(intro,"画面、操控与便携工具，在管理页集中调整。",15);
        button(intro,"管理功能",v->selectPage(1));
        adapterText=text(homePage,"",13);
        updateAdapterText();
        LinearLayout reporting=card(featureUi.experimental);
        reportSwitch=featureUi.toggle(reporting,"运行状态上报",Settings.REPORT_ENABLED,false);
        text(reporting,"开启后，游戏会唤起沃沃头后台并上报当前区服的运行状态。",14);
        features.build(featureUi);
        ui.styleTree(pages);
        updateDeveloperUi();
        selectCategory(saved==null?0:saved.getInt("category",0));
        selectPage(saved==null?0:saved.getInt("page",0));
    }
    private void saveDeveloperLevel(){
        SharedPreferences.Editor edit=prefs.edit().putInt(DeveloperMode.LEVEL_KEY,developerMode.level());
        if(developerMode.level()<2)edit.putBoolean(Settings.REPORT_ENABLED,false);
        edit.apply();
        updateDeveloperUi();
        selectCategory(selectedCategory);
    }
    private void updateDeveloperUi(){categoryTabs.setAvailableCount(DeveloperMode.visibleCategoryCount(developerMode.level()));}
    private final Runnable finishLogoTaps=()->{
        if(selectedPage!=2)return;
        int action=developerMode.finishTaps(android.os.SystemClock.elapsedRealtime());
        if(action==2){showDeveloperDialog();return;}
        if(action==1||action==3){
            saveDeveloperLevel();Toast.makeText(this,action==1?"已启用高级功能":"已恢复基础模式",Toast.LENGTH_SHORT).show();
        }
    };
    private void onLogoTap(){
        handler.removeCallbacks(finishLogoTaps);
        if(developerMode.tap(android.os.SystemClock.elapsedRealtime()))handler.postDelayed(finishLogoTaps,DeveloperMode.RESET_IDLE_MS);
    }
    private void showDeveloperDialog(){
        EditText input=new EditText(this);input.setSingleLine(true);input.setHint("请输入验证码");
        input.setInputType(InputType.TYPE_CLASS_NUMBER|InputType.TYPE_NUMBER_VARIATION_PASSWORD);
        input.setImeOptions(android.view.inputmethod.EditorInfo.IME_ACTION_DONE);
        ui.styleInput(input);
        LinearLayout content=column();content.setPadding(dp(24),dp(8),dp(24),0);content.addView(input);
        Runnable submit=()->{
            if(developerMode.submit(input.getText().toString())){
                saveDeveloperLevel();Toast.makeText(this,"已启用开发者模式",Toast.LENGTH_SHORT).show();
            }
            if(developerDialog!=null)developerDialog.dismiss();
        };
        developerDialog=new android.app.AlertDialog.Builder(this).setTitle("开发者模式").setView(content)
            .setPositiveButton("确认",(dialog,which)->submit.run()).setNegativeButton("取消",null).create();
        developerDialog.setOnDismissListener(dialog->{developerMode.cancel();developerDialog=null;});
        input.setOnEditorActionListener((v,action,event)->{
            if(action==android.view.inputmethod.EditorInfo.IME_ACTION_DONE||
                (event!=null&&(event.getKeyCode()==KeyEvent.KEYCODE_ENTER||event.getKeyCode()==KeyEvent.KEYCODE_NUMPAD_ENTER))){
                if(event==null||event.getAction()==KeyEvent.ACTION_DOWN)submit.run();return true;
            }return false;
        });
        developerDialog.setOnShowListener(dialog->{input.requestFocus();developerDialog.getWindow().setSoftInputMode(android.view.WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_VISIBLE);});
        developerDialog.show();
    }
    private void buildRegionSelector(LinearLayout parent,boolean cnInstalled,boolean osInstalled){
        text(parent,"选择游戏区服（国服 / 国际服配置独立保存）",15);
        int initial=Settings.GAME_OS.equals(activeGame)?1:0;
        regionTabs=new RegionTabs(this,ui,new String[]{"国服","国际服"},
            new boolean[]{cnInstalled,osInstalled},initial,index->selectRegion(index==0?Settings.GAME:Settings.GAME_OS));
        parent.addView(regionTabs,new LinearLayout.LayoutParams(-1,-2));
    }
    private void selectRegion(String game){
        if(game.equals(Settings.activeGame(this)))return;
        Settings.setActiveGame(this,game);
        recreate();  // 按新区服重建页面，管理页加载对应配置文件
    }
    private void updateAdapterText(){
        if(adapterText==null)return;
        boolean os=Settings.GAME_OS.equals(activeGame);
        adapterText.setText("当前适配 · "+(os?"国际服":"国服")+" 7.3 / ARM64");
        if(regionTabs!=null)regionTabs.select(os?1:0);
    }
    private void openGame(){
        String active=Settings.activeGame(this);
        Intent game=getPackageManager().getLaunchIntentForPackage(active);
        if(game!=null)startActivity(game);else Toast.makeText(this,"未找到原神",Toast.LENGTH_SHORT).show();
    }
    LinearLayout column(){LinearLayout v=new LinearLayout(this);v.setOrientation(LinearLayout.VERTICAL);return v;}
    LinearLayout card(LinearLayout parent){return ui.card(parent);}
    private LinearLayout page(int id,String title,String subtitle){
        ScrollView scroll=new ScrollView(this);scroll.setId(id);scroll.setFillViewport(true);scroll.setClipToPadding(false);
        LinearLayout content=column();content.setPadding(dp(24),dp(16),dp(24),dp(24));scroll.addView(content);pages.addView(scroll);
        text(content,title,32).setTypeface(null,android.graphics.Typeface.BOLD);
        text(content,subtitle,14);return content;
    }
    private void buildShell(){
        // Android 8.0 needs a flag for dark navigation bar icons.
        if(Build.VERSION.SDK_INT==Build.VERSION_CODES.O &&
                (getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK)!=Configuration.UI_MODE_NIGHT_YES){
            View decor=getWindow().getDecorView();
            decor.setSystemUiVisibility(decor.getSystemUiVisibility() |
                    View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR | View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR);
        }
        LinearLayout shell=column();shell.setBackgroundColor(ui.background);
        shell.setOnApplyWindowInsetsListener((v,insets)->{v.setPadding(insets.getSystemWindowInsetLeft(),insets.getSystemWindowInsetTop(),insets.getSystemWindowInsetRight(),insets.getSystemWindowInsetBottom());return insets.consumeSystemWindowInsets();});
        pages=new SwipePages(this,index->selectPage(index));shell.addView(pages,new LinearLayout.LayoutParams(-1,0,1));
        homePage=page(R.id.home_scroll,"沃沃头","为你的冒险，添一点顺手。 ");
        managePage=page(R.id.manage_scroll,"管理","按场景整理，按习惯调整。");
        String[] titles={"画面","操控","便携功能","其他功能","实验功能"};
        String[] descriptions={"分辨率、帧率与画面效果","原生键鼠、镜头速度与触控板","合成、日委奖励与探索派遣","界面显示与便捷设置",""};
        categoryTabs=new CategoryTabs(this,ui,titles,index->selectCategory(index));
        managePage.addView(categoryTabs);
        categoryPages=new SwipePages(this,index->selectCategory(index));
        categoryPages.setMinimumHeight(dp(240));
        managePage.addView(categoryPages,new LinearLayout.LayoutParams(-1,-2));
        for(int i=0;i<categories.length;i++){
            categories[i]=column();categoryPages.addView(categories[i],new FrameLayout.LayoutParams(-1,-2));
            if(!descriptions[i].isEmpty()){TextView description=text(categories[i],descriptions[i],14);description.setPadding(0,0,0,dp(16));}
        }
        aboutPage=page(R.id.about_scroll,"关于","简单、直接，专注你的体验。");
        LinearLayout app=card(aboutPage);
        android.widget.ImageView logo=new android.widget.ImageView(this);logo.setImageDrawable(getApplicationInfo().loadIcon(getPackageManager()));app.addView(logo,new LinearLayout.LayoutParams(dp(64),dp(64)));
        logo.setContentDescription("沃沃头 Logo");logo.setOnClickListener(v->onLogoTap());
        text(app,"沃沃头",24);
        try{text(app,"版本 "+getPackageManager().getPackageInfo(getPackageName(),0).versionName+" 仅供学习研究，免费开源，禁止售卖",14);}catch(Exception ignored){}
        text(app,getPackageName(),14);
        LinearLayout info=card(aboutPage);text(info,"使用说明",20);text(info,"在 LSPosed 中启用沃沃头，作用域勾选使用的原神区服。更新模块后，请重新启动游戏。",15);text(info,"图形设置保存后，下次启动原神生效。多数开关和快捷键可在游戏运行时调整。",15);
        text(info,"模块不修改游戏文件或系统分区。",14);
        FrameLayout navHost=new FrameLayout(this);
        navigation=new FloatingNavigation(this,ui,index->selectPage(index));
        FrameLayout.LayoutParams navParams=new FrameLayout.LayoutParams(-1,dp(72),Gravity.CENTER);
        navParams.setMargins(dp(24),dp(8),dp(24),dp(16));navHost.addView(navigation,navParams);
        navHost.addOnLayoutChangeListener((v,l,t,r,b,ol,ot,or,ob)->{
            int width=Math.min(dp(420),Math.max(0,r-l-dp(48)));
            if(navigation.getLayoutParams().width!=width){navigation.getLayoutParams().width=width;navigation.requestLayout();}
        });
        shell.addView(navHost,new LinearLayout.LayoutParams(-1,dp(96)));
        setContentView(shell);
    }
    private void reveal(View view,boolean animate,int direction){
        view.animate().cancel();view.setAlpha(1);view.setTranslationX(0);view.setTranslationY(0);
        if(animate&&android.animation.ValueAnimator.areAnimatorsEnabled()){
            view.setAlpha(0);view.setTranslationX(dp(18)*direction);
            view.animate().alpha(1).translationX(0).setDuration(260).setInterpolator(new android.view.animation.PathInterpolator(.2f,0,0,1)).start();
        }
    }
    private void selectPage(int page){
        int target=Math.max(0,Math.min(2,page)),previous=selectedPage;
        boolean animate=navigationReady&&previous!=target;
        if(target!=2){developerMode.resetTaps();handler.removeCallbacks(finishLogoTaps);}
        if (featureUi != null) featureUi.shortcuts.cancel();
        selectedPage=target;
        for(int i=0;i<3;i++){
            View child=pages.getChildAt(i);child.animate().cancel();child.setAlpha(1);child.setTranslationX(0);
            child.setVisibility(i==selectedPage?View.VISIBLE:View.GONE);
        }
        if(animate)reveal(pages.getChildAt(target),true,target>previous?1:-1);
        pages.setPage(target,3);
        navigation.select(target,animate);navigationReady=true;
    }
    private void selectCategory(int category){
        int target=Math.max(0,Math.min(categories.length-1,category)),previous=selectedCategory;
        if(target>=DeveloperMode.visibleCategoryCount(developerMode.level()))target=0;
        if (featureUi != null) featureUi.shortcuts.cancel();
        selectedCategory=target;
        for(int i=0;i<categories.length;i++){
            categories[i].animate().cancel();categories[i].setAlpha(1);categories[i].setTranslationX(0);
            categories[i].setVisibility(i==selectedCategory?View.VISIBLE:View.GONE);
        }
        boolean animate=navigationReady&&previous!=target;
        categoryPages.setPage(target,DeveloperMode.visibleCategoryCount(developerMode.level()));
        categoryTabs.select(target,animate);
        reveal(categories[target],animate,target>previous?1:-1);
    }
    @Override protected void onSaveInstanceState(Bundle out){
        super.onSaveInstanceState(out);
        out.putString("game",activeGame);
        out.putInt("page",selectedPage);
        out.putInt("category",selectedCategory);
    }
    @Override protected void onRestoreInstanceState(Bundle saved){
        // 切换区服也会重建页面，不能用旧区服的输入覆盖新区服的设置。
        super.onRestoreInstanceState(activeGame.equals(saved.getString("game"))?saved:new Bundle());
    }

    private final SharedPreferences.OnSharedPreferenceChangeListener reportChanges=(p,key)->{
        if(key==null||Settings.REPORT_ENABLED.equals(key)||DeveloperMode.LEVEL_KEY.equals(key))updateReporting();
    };
    private void updateReporting(){
        boolean enabled=Settings.reporting(prefs);
        reportSwitch.setChecked(prefs.getBoolean(Settings.REPORT_ENABLED,false));
        featureUi.showReports(enabled);
        handler.removeCallbacks(refresh);
        if(enabled)refresh.run();
    }
    private final Runnable refresh=new Runnable(){public void run(){
        boolean fresh=System.currentTimeMillis()-ConfigProvider.lastReport<4000;
        features.refresh(fresh);
        handler.postDelayed(this,1000);
    }};
    @Override public void onResume(){super.onResume();
        VovoApplication app=(VovoApplication)getApplication();
        app.observe(()->{
            String message=app.warning();
            syncWarning.setText(message);
            syncWarning.setVisibility(message==null?View.GONE:View.VISIBLE);
        });
        RootProxyService.reconcile(this);
        if(developerMode.level()!=Settings.developerLevel(prefs)){
            developerMode=new DeveloperMode(Settings.developerLevel(prefs));updateDeveloperUi();selectCategory(selectedCategory);
        }
        features.resume();
        prefs.registerOnSharedPreferenceChangeListener(reportChanges);
        updateReporting();
    }
    @Override public boolean dispatchKeyEvent(KeyEvent event){
        return featureUi.shortcuts.dispatch(event) || super.dispatchKeyEvent(event);
    }
    @Override public void onPause(){
        ((VovoApplication)getApplication()).observe(null);
        developerMode.resetTaps();handler.removeCallbacks(finishLogoTaps);
        if(developerDialog!=null)developerDialog.dismiss();
        prefs.unregisterOnSharedPreferenceChangeListener(reportChanges);
        features.pause();
        featureUi.shortcuts.pause();
        handler.removeCallbacks(refresh);super.onPause();
    }
}
