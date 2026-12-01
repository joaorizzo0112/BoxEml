#pragma once
#include "storage.hpp"
#include <algorithm>
#include <array>
#include <cmath>
namespace ad {
struct ExperiencePreferences{bool tvMode=false,vsync=false;};
ExperiencePreferences readExperience(const fs::path&);
struct FrameHistory{
    std::array<float,240> core{},presentation{};
    int coreCount=0,presentationCount=0,coreCursor=0,presentationCursor=0;
    void clear(){*this=FrameHistory{};}
    void addCore(double value){if(!std::isfinite(value)||value<0)return;core[coreCursor++]=float(value);coreCursor%=core.size();coreCount=std::min(int(core.size()),coreCount+1);}
    void addPresentation(double value){if(!std::isfinite(value)||value<0)return;presentation[presentationCursor++]=float(value);presentationCursor%=presentation.size();presentationCount=std::min(int(presentation.size()),presentationCount+1);}
};
struct QualityMeasurement{
    bool active=false,ready=false;
    std::string gameId;
    double seconds=0,targetFps=60;
    unsigned frames=0;
    std::vector<float> costs;
    void start(const std::string& id,double fps){*this=QualityMeasurement{};gameId=id;targetFps=fps;active=true;}
    bool addTime(double dt,const std::string& id){if(!active)return false;if(id!=gameId){active=false;return false;}if(std::isfinite(dt)&&dt>0)seconds+=dt;if(seconds>=30){active=false;ready=frames>=60;return ready;}return false;}
    void addFrame(double ms){if(active){frames++;if(costs.size()<10000)costs.push_back(float(ms));}}
    double speed()const{return seconds>0&&targetFps>0?frames/(seconds*targetFps):0;}
    float percentile95()const{if(costs.empty())return 0;auto copy=costs;std::sort(copy.begin(),copy.end());return copy[std::min(copy.size()-1,size_t(copy.size()*.95))];}
    int recommendation(int resolution)const{if(!ready)return -1;if(speed()<.94)return 0;if(resolution<2&&speed()>=.98&&percentile95()<650.f/targetFps)return 1;return -1;}
};
}
