package com.qi.vovotool;

import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.graphics.drawable.*;
import android.graphics.drawable.shapes.OvalShape;
import android.graphics.drawable.shapes.PathShape;
import android.os.Build;
import android.view.*;
import android.widget.*;

/** Small platform-View palette; no additional runtime UI dependencies. */
final class MaterialUi {
    final int background,surface,navigationSurface,onPrimary,ink,muted,primary,selected,disabled;
    private final int ripple, trackOff, switchTrack;
    private final Drawable.ConstantState switchThumb;
    private final Context context;
    MaterialUi(Context context){
        this.context=context;
        background=context.getColor(R.color.background);
        surface=context.getColor(R.color.surface);
        navigationSurface=context.getColor(R.color.navigation_surface);
        onPrimary=context.getColor(R.color.on_primary);
        ink=context.getColor(R.color.ink);
        muted=context.getColor(R.color.muted);
        primary=context.getColor(R.color.primary);
        selected=context.getColor(R.color.selected);
        disabled=context.getColor(R.color.disabled);
        ripple=context.getColor(R.color.ripple);
        trackOff=context.getColor(R.color.track_off);
        switchTrack=context.getColor(R.color.switch_track);
        switchThumb=createSwitchThumb();
    }
    int dp(int n){return Math.round(n*context.getResources().getDisplayMetrics().density);}
    Drawable round(int color,int radius){GradientDrawable d=new GradientDrawable();d.setColor(color);d.setCornerRadius(dp(radius));return d;}
    LinearLayout card(LinearLayout parent){
        LinearLayout card=new LinearLayout(context);card.setOrientation(LinearLayout.VERTICAL);
        card.setPadding(dp(20),dp(12),dp(20),dp(12));card.setBackground(round(surface,24));
        LinearLayout.LayoutParams params=new LinearLayout.LayoutParams(-1,-2);params.bottomMargin=dp(12);parent.addView(card,params);return card;
    }
    Drawable feedback(int base,int radius){
        StateListDrawable fill=new StateListDrawable();
        fill.addState(new int[]{android.R.attr.state_pressed},round(blend(base,primary,.18f),radius));
        fill.addState(new int[]{},round(base,radius));
        return new RippleDrawable(ColorStateList.valueOf(ripple),fill,round(Color.WHITE,radius));
    }
    static int blend(int a,int b,float f){return (Integer) new android.animation.ArgbEvaluator().evaluate(f,a,b);}
    void pressFeedback(View view){
        android.animation.StateListAnimator states=new android.animation.StateListAnimator();
        android.animation.AnimatorSet pressed=new android.animation.AnimatorSet();
        pressed.playTogether(android.animation.ObjectAnimator.ofFloat(view,"scaleX",.97f),android.animation.ObjectAnimator.ofFloat(view,"scaleY",.97f));pressed.setDuration(90);
        android.animation.AnimatorSet released=new android.animation.AnimatorSet();
        released.playTogether(android.animation.ObjectAnimator.ofFloat(view,"scaleX",1f),android.animation.ObjectAnimator.ofFloat(view,"scaleY",1f));released.setDuration(160);
        states.addState(new int[]{android.R.attr.state_pressed},pressed);states.addState(new int[]{},released);view.setStateListAnimator(states);
    }
    // Flyme dark mode recolors solid drawables even with force-dark disabled.
    // Use a one-pixel texture for each color, so sizes and shadows stay native.
    private Drawable.ConstantState createSwitchThumb(){
        StateListDrawable states=new StateListDrawable();
        states.addState(new int[]{-android.R.attr.state_enabled},knob(20,disabled,true));
        states.addState(new int[]{android.R.attr.state_checked},knob(20,primary,true));
        states.addState(new int[]{},knob(20,context.getColor(R.color.switch_thumb_off),true));
        return states.getConstantState();
    }
    private Drawable knob(int diameter,int color,boolean shadow){
        ShapeDrawable circle=new ShapeDrawable(new OvalShape());
        circle.setIntrinsicWidth(dp(diameter));
        circle.setIntrinsicHeight(dp(diameter));
        Paint paint=circle.getPaint();
        if(shadow){
            // The stock Material switch multiplies its tint by an off-white base.
            color=Color.rgb(Color.red(color)*250/255,Color.green(color)*250/255,Color.blue(color)*250/255);
            paint.setShadowLayer(dp(1),0,dp(1),0x55000000);
        }
        paint.setShader(new BitmapShader(pixel(color),Shader.TileMode.CLAMP,Shader.TileMode.CLAMP));
        return circle;
    }
    private Bitmap pixel(int color){
        Bitmap bitmap=Bitmap.createBitmap(1,1,Bitmap.Config.ARGB_8888);
        bitmap.eraseColor(color);
        return bitmap;
    }
    private Drawable strip(int color){
        return new BitmapDrawable(context.getResources(),pixel(color));
    }
    private void styleSwitch(Switch s){
        s.setTextColor(ink);
        s.setMinHeight(dp(64));
        s.setPaddingRelative(0,dp(8),dp(4),dp(8));
        s.setSwitchPadding(dp(16));
        s.setSwitchMinWidth(dp(40));
        s.setShowText(false);
        s.setSplitTrack(false);
        s.setThumbTintList(null);
        s.setTrackTintList(null);
        s.setThumbDrawable(switchThumb.newDrawable(context.getResources()));
        LayerDrawable track=new LayerDrawable(new Drawable[]{round(switchTrack,7)});
        track.setLayerGravity(0,Gravity.CENTER);
        track.setLayerWidth(0,dp(24));
        track.setLayerHeight(0,dp(14));
        s.setTrackDrawable(track);
        s.refreshDrawableState();
    }
    private Drawable underline(int color,int height){
        LayerDrawable line=new LayerDrawable(new Drawable[]{strip(color)});
        line.setLayerGravity(0,Gravity.BOTTOM|Gravity.FILL_HORIZONTAL);
        line.setLayerHeight(0,dp(height));
        return line;
    }
    void styleInput(TextView input){
        StateListDrawable lines=new StateListDrawable();
        lines.addState(new int[]{-android.R.attr.state_enabled},underline(trackOff,1));
        lines.addState(new int[]{android.R.attr.state_focused},underline(primary,2));
        lines.addState(new int[]{},underline(disabled,1));
        input.setTextColor(ink);
        input.setHintTextColor(muted);
        input.setMinHeight(dp(52));
        int start=input.getPaddingStart(),end=input.getPaddingEnd();
        int top=input.getPaddingTop(),bottom=input.getPaddingBottom();
        input.setBackgroundTintList(null);
        input.setBackground(lines);
        input.setPaddingRelative(start,top,end,Math.max(bottom,dp(8)));
    }
    private void styleSlider(SeekBar seek){
        StateListDrawable filled=new StateListDrawable();
        filled.addState(new int[]{-android.R.attr.state_enabled},strip(disabled));
        filled.addState(new int[]{},strip(primary));
        LayerDrawable track=new LayerDrawable(new Drawable[]{
                round(trackOff,1),new ClipDrawable(filled,Gravity.LEFT,ClipDrawable.HORIZONTAL)});
        track.setId(0,android.R.id.background);
        track.setId(1,android.R.id.progress);
        for(int i=0;i<2;i++){
            track.setLayerGravity(i,Gravity.CENTER_VERTICAL|Gravity.FILL_HORIZONTAL);
            track.setLayerHeight(i,dp(2));
        }
        seek.setProgressBackgroundTintList(null);
        seek.setProgressTintList(null);
        seek.setThumbTintList(null);
        seek.setProgressDrawable(track);
        // SeekBar measures its touch area from the thumb's intrinsic size.
        StateListDrawable handle=new StateListDrawable();
        handle.addState(new int[]{-android.R.attr.state_enabled},new InsetDrawable(knob(12,disabled,false),dp(10)));
        handle.addState(new int[]{android.R.attr.state_pressed},new InsetDrawable(knob(16,primary,false),dp(8)));
        handle.addState(new int[]{},new InsetDrawable(knob(12,primary,false),dp(10)));
        seek.setThumb(handle);
        seek.setSplitTrack(false);
        seek.refreshDrawableState();
    }
    void styleTree(View view){
        if(Build.VERSION.SDK_INT>=29)view.setForceDarkAllowed(false);
        // Tabs manage their own selection and disabled colors, including during a drag.
        if(view instanceof RegionTabs || view instanceof CategoryTabs)return;
        if(view instanceof TextView && !(view instanceof android.widget.RadioButton)){TextView t=(TextView)view;t.setTextColor(t.getTextSize()/context.getResources().getDisplayMetrics().scaledDensity<=15?muted:ink);t.setFontFeatureSettings("kern");}
        if(view instanceof Switch)styleSwitch((Switch)view);
        else if(view instanceof Button && !(view instanceof android.widget.RadioButton)){Button b=(Button)view;b.setAllCaps(false);b.setTextColor(primary);b.setTextSize(14);b.setMinHeight(dp(48));b.setStateListAnimator(null);b.setElevation(0);b.setTranslationZ(0);b.setBackground(feedback(selected,24));pressFeedback(b);ViewGroup.LayoutParams old=b.getLayoutParams();if(old instanceof LinearLayout.LayoutParams){LinearLayout.LayoutParams lp=(LinearLayout.LayoutParams)old;lp.height=-2;lp.topMargin=dp(8);lp.bottomMargin=dp(4);b.setLayoutParams(lp);}b.setPadding(dp(16),dp(12),dp(16),dp(12));}
        else if(view instanceof EditText)styleInput((EditText)view);
        else if(view instanceof SeekBar)styleSlider((SeekBar)view);
        if(view instanceof ViewGroup){ViewGroup group=(ViewGroup)view;for(int i=0;i<group.getChildCount();i++)styleTree(group.getChildAt(i));}
    }
    ShapeDrawable icon(int kind){
        // Flyme darkens lines and points differently from circles. Draw all
        // strokes of each icon in a single path, including the round-capped dot.
        Path path=new Path();
        if(kind==0){
            path.moveTo(3,11);path.lineTo(12,3);path.lineTo(21,11);
            path.moveTo(5,10);path.lineTo(5,21);path.lineTo(10,21);path.lineTo(10,15);
            path.lineTo(14,15);path.lineTo(14,21);path.lineTo(19,21);path.lineTo(19,10);
        }else if(kind==1){
            for(int y=6;y<=18;y+=6){
                path.moveTo(3,y);path.lineTo(21,y);
            }
            path.addCircle(8,6,2,Path.Direction.CW);
            path.addCircle(16,12,2,Path.Direction.CW);
            path.addCircle(9,18,2,Path.Direction.CW);
        }else{
            path.addCircle(12,12,9,Path.Direction.CW);
            path.moveTo(12,11);path.lineTo(12,17);
            path.moveTo(12,6.95f);path.lineTo(12,7.05f);
        }
        ShapeDrawable icon=new ShapeDrawable(new PathShape(path,24,24));
        icon.setIntrinsicWidth(dp(24));
        icon.setIntrinsicHeight(dp(24));
        Paint paint=icon.getPaint();
        paint.setStyle(Paint.Style.STROKE);
        paint.setStrokeWidth(1.8f);
        paint.setStrokeJoin(Paint.Join.ROUND);
        paint.setStrokeCap(Paint.Cap.ROUND);
        return icon;
    }
}
