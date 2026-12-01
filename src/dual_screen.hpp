#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>
namespace ad {
struct DualScreenView {
    bool single=false,bottomFirst=false;
    mutable unsigned nativeWidth=0,nativeHalf=0;
    int layout=0; // vertical, horizontal, picture-in-picture
    bool touch(float x,float y,bool wideTop,int16_t& outX,int16_t& outY)const{
        if(x<0||x>1||y<0||y>1)return false;
        float margin=wideTop?.1f:0.f;
        if(single){if(!bottomFirst)return false;x=margin+x*(1-2*margin);}
        else if(layout==1){bool left=x<.5f;if(left!=bottomFirst)return false;x=left?x*2:(x-.5f)*2;}
        else if(layout==2){
            float left=nativeWidth?1.f-float(std::max(1u,nativeWidth/3))/nativeWidth:2.f/3;
            float top=nativeHalf?1.f-float(std::max(1u,nativeHalf/3))/nativeHalf:2.f/3;
            bool inset=x>=left&&y>=top;
            if(inset==bottomFirst)return false;
            if(inset){x=(x-left)/(1-left);y=(y-top)/(1-top);}
        }else{bool upper=y<.5f;if(upper!=bottomFirst)return false;y=upper?y*2:(y-.5f)*2;}
        if(x<margin||x>1-margin)return false;
        outX=static_cast<int16_t>((2*x-1)*32767);
        outY=static_cast<int16_t>(y*32767);
        return true;
    }
    void compose(std::vector<uint32_t>& image,unsigned& width,unsigned& height,bool wideTop)const{
        if(height<2||height%2||image.size()!=size_t(width)*height)return;
        const unsigned half=height/2;nativeWidth=width;nativeHalf=half;
        if(single){
            unsigned crop=bottomFirst&&wideTop?width*4/5:width;
            size_t offset=(bottomFirst?size_t(width)*half:0)+(width-crop)/2;
            if(offset)for(unsigned y=0;y<half;++y)std::copy_n(image.data()+offset+size_t(y)*width,crop,image.data()+size_t(y)*crop);
            width=crop;height=half;image.resize(size_t(crop)*half);return;
        }
        if(layout==1){
            std::vector<uint32_t> out(size_t(width)*height);
            for(unsigned y=0;y<half;++y){
                auto first=(size_t(y)+(bottomFirst?half:0))*width,second=(size_t(y)+(bottomFirst?0:half))*width;
                std::copy_n(image.data()+first,width,out.data()+size_t(y)*width*2);
                std::copy_n(image.data()+second,width,out.data()+size_t(y)*width*2+width);
            }
            width*=2;height=half;image.swap(out);return;
        }
        if(layout==2){
            auto source=std::move(image);image.resize(size_t(width)*half);
            std::copy_n(source.data()+(bottomFirst?size_t(width)*half:0),image.size(),image.data());
            unsigned insetW=std::max(1u,width/3),insetH=std::max(1u,half/3),left=width-insetW,top=half-insetH;
            for(unsigned y=0;y<insetH;++y)for(unsigned x=0;x<insetW;++x)
                image[size_t(top+y)*width+left+x]=source[(size_t(y)*half/insetH+(bottomFirst?0:half))*width+size_t(x)*width/insetW];
            height=half;return;
        }
        if(bottomFirst)std::rotate(image.begin(),image.begin()+size_t(width)*half,image.end());
    }
};
}
