#pragma once

bool(*realQualityFloat)(void*,float)=nullptr;
float vegetationValue(const char* name,float v,int percentage){
    if(!std::isfinite(v)||v<0||percentage>=100)return v;
    struct Rule{const char* name;float minimum;};
    static const Rule rules[]={
        {"terrainDistance",50},{"shaderLODDistance",0},{"lightViewDistanceRatio",.1f},
        {"terrainBlendDistance",10},{"meshDepthBlendDistance",1},{"textureStreamingBudget",16},
        {"viewDistanceRatio",0},{"shadowDistance",0},{"characterGroupHairEffectMaximumDistance",0}};
    for(const auto& r:rules)if(std::strcmp(name,r.name)==0)return std::max(r.minimum,v*percentage/100.f);
    return v;
}
bool qualityFloatHook(void* name,float v){
    auto c=graphicsConfiguration();float out=v;
    int length=read<int>(reinterpret_cast<P>(name)+offsets().stringLength,-1);char key[97]{};char16_t raw[96]{};
    if(graphicsVerified&&c.active&&length>0&&length<=96&&readMemory(reinterpret_cast<P>(name)+offsets().stringData,raw,length*2)){
        bool ascii=true;for(int i=0;i<length;i++){if(raw[i]>127){ascii=false;break;}key[i]=char(raw[i]);}
        if(ascii)out=vegetationValue(key,v,c.vegetation);
    }
    bool r=realQualityFloat(name,out);if(r&&out!=v)graphicsQuality++;
    return r;
}
