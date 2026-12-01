#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>
namespace ad {
struct VideoRect{float x,y,w,h;};
inline VideoRect videoRect(float w,float h,int mode,unsigned sourceWidth=240,unsigned sourceHeight=160,float aspect=1.5f){
    w=std::max(1.f,w);h=std::max(1.f,h);
    if(mode==2)return {0,0,w,h};
    sourceWidth=std::max(1u,sourceWidth);sourceHeight=std::max(1u,sourceHeight);
    if(mode==1){float scale=std::min(w/sourceWidth,h/sourceHeight);if(scale>=1)scale=std::floor(scale);return {(w-sourceWidth*scale)/2,(h-sourceHeight*scale)/2,sourceWidth*scale,sourceHeight*scale};}
    if(!std::isfinite(aspect)||aspect<=0)aspect=float(sourceWidth)/sourceHeight;
    float imageWidth=std::min(w,h*aspect),imageHeight=imageWidth/aspect;
    return {(w-imageWidth)/2,(h-imageHeight)/2,imageWidth,imageHeight};
}
// High-resolution 3D is already enlarged by the core. Avoid scaling it 4x
// again on the CPU and allocating oversized presentation textures.
inline int presentationFilter(int filter,unsigned width,unsigned height,bool efficient=false){
    return filter==3&&(efficient||width>640||height>512)?1:filter;
}
// Independent implementation of the published Scale2x neighborhood rules.
inline std::vector<uint32_t> scale2(const std::vector<uint32_t>& src,unsigned w,unsigned h){
    if(!w||!h||src.size()!=size_t(w)*h||w>4096||h>4096)throw std::invalid_argument("Invalid video frame");
    std::vector<uint32_t> out(size_t(w)*h*4);
    for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
        auto e=src[y*w+x],b=src[(y?y-1:y)*w+x],d=src[y*w+(x?x-1:x)],f=src[y*w+std::min(x+1,w-1)],g=src[std::min(y+1,h-1)*w+x];
        uint32_t a=e,c=e,i=e,j=e;
        if(b!=g&&d!=f){a=d==b?d:e;c=b==f?f:e;i=d==g?d:e;j=g==f?f:e;}
        size_t at=size_t(y*2)*(w*2)+x*2;out[at]=a;out[at+1]=c;out[at+w*2]=i;out[at+w*2+1]=j;
    }return out;
}
inline std::vector<uint32_t> smooth4(const std::vector<uint32_t>& src,unsigned w,unsigned h,int strength){
    auto twice=scale2(src,w,h);auto out=scale2(twice,w*2,h*2);strength=std::clamp(strength,0,100);
    for(unsigned y=0;y<h*4;y++)for(unsigned x=0;x<w*4;x++){
        auto original=src[(y/4)*w+x/4],v=out[y*w*4+x];uint32_t mixed=0xFF000000;
        for(int shift:{0,8,16})mixed|=((((original>>shift)&255)*(100-strength)+((v>>shift)&255)*strength+50)/100)<<shift;
        out[y*w*4+x]=mixed;
    }return out;
}
}
