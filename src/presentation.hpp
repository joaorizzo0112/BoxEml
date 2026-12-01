#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <string>
#include <utility>
namespace ad {
// Presentation data only. No achievement evaluation or save data lives here.
struct AchievementNotice {
    uint32_t id=0,points=0;
    std::string title,description,gameId;
    std::filesystem::path badgeFile;
};
struct CarouselMotion {
    float offset=0,downX=0,downY=0,downOffset=0;
    int target=0;
    bool dragging=false;
    void begin(float x,float y){downX=x;downY=y;downOffset=offset;dragging=false;}
    void drag(float x,float y,float width){
        float dx=x-downX,dy=y-downY;
        if(std::abs(dx)>6&&std::abs(dx)>std::abs(dy)*1.2f)dragging=true;
        if(dragging)offset=std::clamp(downOffset-dx/std::max(1.f,width),0.f,1.f);
    }
    void release(){if(dragging)target=offset>=.5f?1:0;dragging=false;}
    void step(float dt,bool reduced){if(dragging)return;offset=reduced?float(target):offset+(target-offset)*(1-std::exp(-18*std::max(0.f,dt)));if(std::abs(offset-target)<.001f)offset=float(target);}
    void reset(){offset=0;target=0;dragging=false;}
};
struct NoticeEnvelope {float opacity=0,shift=0,shine=-1;};
inline float popupEase(float t){
    t=std::clamp(t,0.f,1.f);float low=0,high=1,u=t;
    // Solve x(u) for cubic-bezier(.2,.9,.3,1), then evaluate y(u).
    for(int i=0;i<16;i++){u=(low+high)*.5f;float x=3*(1-u)*(1-u)*u*.2f+3*(1-u)*u*u*.3f+u*u*u;if(x<t)low=u;else high=u;}
    return 3*(1-u)*(1-u)*u*.9f+3*(1-u)*u*u+u*u*u;
}
inline NoticeEnvelope noticeEnvelope(double age,bool reduced){
    if(age<0||age>=6)return {};
    float entry=std::clamp(float(age/.5),0.f,1.f),exit=std::clamp(float((age-5.5)/.5),0.f,1.f);
    return {entry*(1-exit),reduced?0.f:1.2f*(1-popupEase(entry)+popupEase(exit)),!reduced&&age>=.15&&age<=1.05?float((age-.15)/.9):-1.f};
}
class AchievementNotices {
public:
    void push(AchievementNotice notice){items.push_back(std::move(notice));}
    void advance(double dt){if(items.empty())return;age+=std::max(0.,dt);while(age>=6&&!items.empty()){items.pop_front();age-=6;}if(items.empty())age=0;}
    const AchievementNotice* current()const{return items.empty()?nullptr:&items.front();}
    size_t size()const{return items.size();}
    double elapsed()const{return age;}
private:
    std::deque<AchievementNotice> items;
    double age=0;
};
}
