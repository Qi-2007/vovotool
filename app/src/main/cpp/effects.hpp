#pragma once

RenderSize effectSize(RenderSize s, const GraphicsConfig& c) {
    const auto w = s.width, h = s.height;
    const int tw=c.resolution?c.width:c.nativeWidth,th=c.resolution?c.height:c.nativeHeight;
    // Only the same half/quarter-size landscape targets recognized by reshook.
    const int sw=graphicsSourceWidth.load()>0?graphicsSourceWidth.load():c.nativeWidth;
    const int sh=graphicsSourceHeight.load()>0?graphicsSourceHeight.load():c.nativeHeight;
    const int sceneW=graphicsSceneWidth.load(),sceneH=graphicsSceneHeight.load();
    for(int divisor:{2,4})if((std::abs(int(w)-sw/divisor)<=3&&std::abs(int(h)-sh/divisor)<=3)||
        (sceneW>0&&std::abs(int(w)-sceneW/divisor)<=3&&std::abs(int(h)-sceneH/divisor)<=3)){
        s.newWidth=std::max(w,uint32_t(divisor==2?std::min(tw,int(w)*2):tw)&~1u);
        s.newHeight=std::max(h,uint32_t(divisor==2?std::min(th,int(h)*2):th)&~1u);break;
    }
    return s;
}
