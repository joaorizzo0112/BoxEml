#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
namespace ad {
struct ColorTuning {
    int brightness=0,contrast=100,saturation=100,temperature=0;
    bool operator==(const ColorTuning& c)const{return brightness==c.brightness&&contrast==c.contrast&&saturation==c.saturation&&temperature==c.temperature;}
    bool operator!=(const ColorTuning& c)const{return !(*this==c);}
};
inline ColorTuning boundedColors(ColorTuning c){c.brightness=std::clamp(c.brightness,-50,50);c.contrast=std::clamp(c.contrast,50,150);c.saturation=std::clamp(c.saturation,0,200);c.temperature=std::clamp(c.temperature,-100,100);return c;}
inline std::vector<uint32_t> tuneColors(const std::vector<uint32_t>& input,ColorTuning c){
    c=boundedColors(c);if(c==ColorTuning{})return input;auto out=input;
    for(auto& p:out){float r=float((p>>16)&255),g=float((p>>8)&255),b=float(p&255);float l=.2126f*r+.7152f*g+.0722f*b;float saturation=c.saturation/100.f;
        r=l+(r-l)*saturation;g=l+(g-l)*saturation;b=l+(b-l)*saturation;
        auto channel=[&](float v,float warmth){return uint32_t(std::clamp(std::lround((v-127.5f)*(c.contrast/100.f)+127.5f+c.brightness*2.55f+warmth),0l,255l));};
        p=(p&0xFF000000)|(channel(r,c.temperature*.35f)<<16)|(channel(g,0)<<8)|channel(b,-c.temperature*.35f);
    }return out;
}
}
