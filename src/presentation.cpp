#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "app.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
namespace ad {
namespace ui=ImGui;
namespace {
const ImVec4 accent{.68f,.63f,1,1};
void fit(ImDrawList* d,SDL_Texture* texture,ImVec2 p,ImVec2 size,bool crop=false,float alpha=1){
    int w=1,h=1;if(SDL_QueryTexture(texture,nullptr,nullptr,&w,&h)!=0||w<1||h<1)return;
    float scale=crop?std::max(size.x/w,size.y/h):std::min(size.x/w,size.y/h);
    ImVec2 scaled{w*scale,h*scale};auto color=IM_COL32(255,255,255,int(255*alpha));
    if(crop){ImVec2 uv{(1-size.x/scaled.x)/2,(1-size.y/scaled.y)/2};d->AddImage((ImTextureID)(intptr_t)texture,p,{p.x+size.x,p.y+size.y},uv,{1-uv.x,1-uv.y},color);}
    else{ImVec2 start{p.x+(size.x-scaled.x)/2,p.y+(size.y-scaled.y)/2};d->AddImage((ImTextureID)(intptr_t)texture,start,{start.x+scaled.x,start.y+scaled.y},{0,0},{1,1},color);}
}
ImU32 ink(int r,int g,int b,float opacity){return IM_COL32(r,g,b,int(255*std::clamp(opacity,0.f,1.f)));}
size_t nextCharacter(const std::string& text,size_t at){if(at>=text.size())return at;unsigned char c=text[at];size_t n=c<0x80?1:c<0xE0?2:c<0xF0?3:4;return std::min(text.size(),at+n);}
std::string oneLine(ImFont* f,float size,std::string text,float width){
    std::replace(text.begin(),text.end(),'\n',' ');std::replace(text.begin(),text.end(),'\r',' ');
    if(f->CalcTextSizeA(size,1e6f,0,text.c_str()).x<=width)return text;
    const std::string dots="…";float limit=std::max(0.f,width-f->CalcTextSizeA(size,1e6f,0,dots.c_str()).x);size_t at=0,last=0;
    while(at<text.size()){at=nextCharacter(text,at);if(f->CalcTextSizeA(size,1e6f,0,text.c_str(),text.c_str()+at).x>limit)break;last=at;}
    return text.substr(0,last)+dots;
}
std::vector<std::string> twoLines(ImFont* f,const std::string& text,float width){
    std::string clean=text;std::replace(clean.begin(),clean.end(),'\n',' ');std::replace(clean.begin(),clean.end(),'\r',' ');
    if(f->CalcTextSizeA(12,1e6f,0,clean.c_str()).x<=width)return {clean};
    size_t at=0,end=0,lastSpace=0;
    while(at<clean.size()){size_t next=nextCharacter(clean,at);if(f->CalcTextSizeA(12,1e6f,0,clean.c_str(),clean.c_str()+next).x>width)break;if(clean[at]==' ')lastSpace=at;end=next;at=next;}
    if(lastSpace>0)end=lastSpace;if(!end)end=nextCharacter(clean,0);auto rest=clean.substr(end);rest.erase(0,rest.find_first_not_of(' '));
    return {clean.substr(0,end),oneLine(f,12,rest,width)};
}
void spacedText(ImDrawList* d,ImFont* f,ImVec2 p,ImU32 color,const char* text){
    for(auto c=text;*c;c++){d->AddText(f,11,p,color,c,c+1);p.x+=f->CalcTextSizeA(11,1e6f,0,c,c+1).x+.88f;}
}
void gradient(ImDrawList* d,ImVec2 p,ImVec2 size,float alpha){
    int first=d->VtxBuffer.Size;d->AddRectFilled(p,{p.x+size.x,p.y+size.y},IM_COL32_WHITE,10);
    for(int i=first;i<d->VtxBuffer.Size;i++){auto& v=d->VtxBuffer[i];float t=std::clamp(((v.pos.x-p.x)/size.x+(v.pos.y-p.y)/size.y)*.5f,0.f,1.f);float coverage=float((v.col>>IM_COL32_A_SHIFT)&255)/255;
        v.col=ink(int(42+(27-42)*t),int(63+(40-63)*t),int(95+(56-95)*t),alpha*coverage);}
}
void trophy(ImDrawList* d,ImVec2 p,float alpha){
    auto gold=ink(222,186,91,alpha);auto shade=ink(94,77,43,alpha);
    d->AddRectFilled(p,{p.x+64,p.y+64},ink(29,39,55,alpha),6);
    ImVec2 cup[]={{p.x+18,p.y+14},{p.x+46,p.y+14},{p.x+43,p.y+33},{p.x+36,p.y+40},{p.x+28,p.y+40},{p.x+21,p.y+33}};
    d->AddConvexPolyFilled(cup,6,gold);d->AddRect({p.x+10,p.y+17},{p.x+24,p.y+32},gold,5,0,3);d->AddRect({p.x+40,p.y+17},{p.x+54,p.y+32},gold,5,0,3);
    d->AddRectFilled({p.x+29,p.y+38},{p.x+35,p.y+48},gold,2);d->AddRectFilled({p.x+22,p.y+48},{p.x+42,p.y+53},gold,2);d->AddLine({p.x+23,p.y+19},{p.x+25,p.y+29},shade,2);
}
}
void App::refreshMotionPreference(){
    reduceMotion=false;
#ifdef _WIN32
    BOOL animate=TRUE;if(SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animate,0))reduceMotion=!animate;
#endif
    // Deterministic native tests and non-Windows desktop sessions may supply this preference.
    if(auto value=std::getenv("BOXEML_REDUCED_MOTION"))reduceMotion=std::strcmp(value,"1")==0;
}
void App::presentAchievement(const AchievementNotice& notice){refreshMotionPreference();achievementNotices.push(notice);}
void App::cardCarousel(const std::string& id,float width,float height,SDL_Texture* cover){
    
    auto origin=ui::GetCursorScreenPos();auto d=ui::GetWindowDrawList();auto& io=ui::GetIO();auto& motion=carousels[id];
    auto entry=store.find(id);bool ex=!fs::is_regular_file(store.state(id,0))&&entry&&modern(entry->system);bool saved=fs::exists(ex?autoState(store,*entry):store.state(id,0));float imageH=height-(saved?20.f:0.f);if(!saved)motion.reset();
    ui::InvisibleButton("Capa e último estado",{width,imageH},ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_EnableNav);
    bool hovered=ui::IsItemHovered(),focused=ui::IsItemFocused();
    if(saved){
        if(ui::IsItemActivated())motion.begin(io.MousePos.x,io.MousePos.y);
        if(ui::IsItemActive()&&io.MouseDown[0])motion.drag(io.MousePos.x,io.MousePos.y,width);
        if(ui::IsItemDeactivated())motion.release();
        if(hovered&&io.MouseWheelH!=0){motion.target=std::clamp(motion.target+(io.MouseWheelH<0?1:-1),0,1);}
        if(focused){if(ui::IsKeyPressed(ImGuiKey_RightArrow))motion.target=1;if(ui::IsKeyPressed(ImGuiKey_LeftArrow))motion.target=0;}
        motion.step(io.DeltaTime,reduceMotion);
    }
    d->AddRectFilled(origin,{origin.x+width,origin.y+imageH},IM_COL32(36,33,62,255),7);
    d->PushClipRect(origin,{origin.x+width,origin.y+imageH},true);
    for(int slide=0;slide<(saved?2:1);slide++){
        ImVec2 p{origin.x+(slide-motion.offset)*width,origin.y};
        if(slide==0){
            if(cover)fit(d,cover,p,{width,imageH});
            else{
                d->AddRectFilledMultiColor(p,{p.x+width,p.y+imageH},IM_COL32(58,49,93,255),IM_COL32(31,48,66,255),IM_COL32(19,22,36,255),IM_COL32(35,29,60,255));
                auto game=store.find(id);auto label=game?systemInfo(game->system).name:"Box Emulator";d->AddText(font,font->FontSize,{p.x+16,p.y+13},IM_COL32(174,164,240,255),label);
                auto icon=thumbnail(store.gameIcon(id));if(icon)fit(d,icon,{p.x+width/2-42,p.y+48},{84,84});
                else{ImVec2 q{p.x+width/2-40,p.y+53};d->AddRect(q,{q.x+80,q.y+65},IM_COL32(166,155,230,255),8,0,3);d->AddRectFilled({q.x+12,q.y+12},{q.x+68,q.y+44},IM_COL32(17,20,32,255),3);}
                if(imageH>200)if(auto g=store.find(id))d->AddText(large,large->FontSize,{p.x+16,p.y+imageH*.60f},IM_COL32(225,224,247,255),g->title.c_str(),nullptr,width-30);
            }
        }else{
            if(auto preview=thumbnail(ex?autoPreview(store,*entry):store.thumbnail(id,0)))fit(d,preview,p,{width,imageH});
            else d->AddText(font,font->FontSize,{p.x+14,p.y+imageH/2-8},IM_COL32(172,174,192,255),"Prévia indisponível");
            d->AddRectFilled({p.x,p.y+imageH-26},{p.x+width,p.y+imageH},IM_COL32(12,13,21,220));
            d->AddText(font,13,{p.x+10,p.y+imageH-20},IM_COL32(240,238,250,255),"Último estado");
        }
    }
    d->PopClipRect();
    if(saved){
        int active=motion.dragging?(motion.offset>=.5f?1:0):motion.target;
        float x=origin.x+(width-38)/2,y=origin.y+imageH+10;
        for(int i=0;i<2;i++){
            float dotWidth=i==active?22.f:8.f;float center=x+dotWidth/2;
            ui::SetCursorScreenPos({center-12,y-10});const char* label=i==0?"Capa":"Último estado";
            if(ui::InvisibleButton(label,{24,20},ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_EnableNav)){motion.target=i;motion.dragging=false;}
            if(ui::IsItemHovered())ui::SetTooltip("%s",label);
            auto color=i==active?ui::GetColorU32(accent):IM_COL32(104,104,129,150);
            d->AddRectFilled({x,y-4},{x+dotWidth,y+4},color,4);
            if(ui::IsItemFocused()&&io.NavVisible)d->AddRect({center-13,y-9},{center+13,y+9},ui::GetColorU32(accent),5);
            
            x+=dotWidth+8;
        }
    }
    
    ui::SetCursorScreenPos(origin); // The caller keeps the original image-area height and all following card positions.
}
void App::drawAchievementNotice(){
    auto notice=achievementNotices.current();if(!notice)return;auto& io=ui::GetIO();auto state=noticeEnvelope(achievementNotices.elapsed(),reduceMotion);
    bool compact=io.DisplaySize.x<600;float width=compact?std::max(1.f,io.DisplaySize.x-24):340.f,height=112;
    float bottom=compact?12.f+std::max(0.f,ui::GetStyle().DisplaySafeAreaPadding.y):20.f;
    ImVec2 p{compact?(io.DisplaySize.x-width)/2:io.DisplaySize.x-20-width,io.DisplaySize.y-bottom-height};p.x+=width*state.shift;
    auto d=ui::GetForegroundDrawList();d->PushClipRect({0,0},io.DisplaySize,true);
    for(int i=18;i>0;i-=3)d->AddRectFilled({p.x-i*.45f,p.y-i*.25f+4},{p.x+width+i*.45f,p.y+height+i*.45f+4},ink(0,0,0,.085f*state.opacity),10+i*.5f);
    gradient(d,p,{width,height},state.opacity);d->AddRect(p,{p.x+width,p.y+height},ink(255,255,255,.12f*state.opacity),10,0,1);
    if(state.shine>=0){
        d->PushClipRect({p.x+10,p.y+1},{p.x+width-10,p.y+height-1},true);
        float band=width*.20f,center=p.x-width+state.shine*width*2.5f;
        for(int i=0;i<10;i++){float a=center+band*i/10,b=center+band*(i+1)/10;ImVec2 q[]={{a,p.y},{b,p.y},{b-height*.65f,p.y+height},{a-height*.65f,p.y+height}};
            float light=std::sin((i+.5f)/10*3.14159265f)*.16f*state.opacity;d->AddConvexPolyFilled(q,4,ink(255,255,255,light));}
        d->PopClipRect();
    }
    SDL_Texture* image=notice->badgeFile.empty()?nullptr:thumbnail(notice->badgeFile);
    if(!image&&!notice->gameId.empty()){image=thumbnail(store.cover(notice->gameId));if(!image)image=thumbnail(store.remoteCover(notice->gameId));}
    ImVec2 imagePos{p.x+12,p.y+24};
    if(image){
        int tw=1,th=1;SDL_QueryTexture(image,nullptr,nullptr,&tw,&th);float ratio=float(tw)/std::max(1,th);ImVec2 a{0,0},b{1,1};if(ratio>1){a.x=(1-1/ratio)/2;b.x=1-a.x;}else{a.y=(1-ratio)/2;b.y=1-a.y;}
        d->AddImageRounded((ImTextureID)(intptr_t)image,imagePos,{imagePos.x+64,imagePos.y+64},a,b,ink(255,255,255,state.opacity),6);
    }else trophy(d,imagePos,state.opacity);
    std::string points=std::to_string(notice->points)+(notice->points==1?" ponto":" pontos");float pillWidth=noticeLabelFont->CalcTextSizeA(11,1e6f,0,points.c_str()).x+14;
    ImVec2 pill{p.x+width-12-pillWidth,p.y+10};d->AddRectFilled(pill,{pill.x+pillWidth,pill.y+19},ink(91,72,35,.86f*state.opacity),10);d->AddRect(pill,{pill.x+pillWidth,pill.y+19},ink(222,186,91,.3f*state.opacity),10);
    d->AddText(noticeLabelFont,11,{pill.x+7,pill.y+3},ink(245,208,121,state.opacity),points.c_str());
    float textX=p.x+88,textWidth=std::max(1.f,width-100);
    // Keep the header clear of the points pill, retaining the requested 11 px tracking.
    float labelWidth=0;const char* label="CONQUISTA DESBLOQUEADA";
    for(auto c=label;*c;c++)labelWidth+=noticeLabelFont->CalcTextSizeA(11,1e6f,0,c,c+1).x+.88f;
    float headerY=pill.x-textX>labelWidth+6?p.y+16:p.y+32;
    spacedText(d,noticeLabelFont,{textX,headerY},ink(143,180,217,state.opacity),label);
    float titleY=headerY+18;auto title=oneLine(noticeTitleFont,15,notice->title,textWidth);
    d->AddText(noticeTitleFont,15,{textX,titleY},ink(255,255,255,state.opacity),title.c_str());d->AddText(noticeTitleFont,15,{textX+.32f,titleY},ink(255,255,255,.70f*state.opacity),title.c_str());
    auto lines=twoLines(noticeDescriptionFont,notice->description,textWidth);for(size_t i=0;i<lines.size();i++)d->AddText(noticeDescriptionFont,12,{textX,titleY+22+14*float(i)},ink(157,176,196,state.opacity),lines[i].c_str());
    
    d->PopClipRect();
}
}
