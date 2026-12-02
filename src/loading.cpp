#include "loading.hpp"
#include "app.hpp"
#include "version.hpp"
#include "stb_image.h"
#include <algorithm>
#include <cmath>
namespace ad {
namespace {
namespace ui=ImGui;
void center(ImDrawList* d,ImFont* f,float size,float x,float y,ImU32 col,const std::string& s,float limit){
    ImVec2 measured=f->CalcTextSizeA(size,FLT_MAX,0,s.c_str());
    if(measured.x>limit){size*=std::max(.65f,limit/measured.x);measured=f->CalcTextSizeA(size,FLT_MAX,limit,s.c_str());}
    d->AddText(f,size,{x-measured.x/2,y},col,s.c_str(),nullptr,limit);
}
void rail(ImDrawList* d,float x,float y,float w,float v){
    d->AddRectFilled({x-w/2,y},{x+w/2,y+5},IM_COL32(85,105,141,115),3);
    if(v>0)d->AddRectFilled({x-w/2,y},{x-w/2+w*std::min(1.f,v),y+5},IM_COL32(53,199,214,255),3);
}
void backdrop(ImDrawList* draw,ImVec2 sz,int r,int g,int b){
    draw->AddRectFilledMultiColor({0,0},sz,IM_COL32(r,g,b,255),IM_COL32(r-4,g-4,b-4,255),IM_COL32(r-6,g-6,b-6,255),IM_COL32(r,g,b,255));
    auto center=ImVec2(sz.x*.5f,sz.y*.43f);float radius=std::min(sz.x*.64f,sz.y*.85f);
    for(int i=32;i>0;--i)draw->AddCircleFilled(center,radius*i/32.f,IM_COL32(r*2+9,g*2+23,b*2+35,9),80);
}
void imageFit(ImDrawList* d,SDL_Texture* t,ImVec2 a,ImVec2 b){
    int w=0,h=0;if(!t||SDL_QueryTexture(t,nullptr,nullptr,&w,&h)||w<1||h<1)return;
    float scale=std::min((b.x-a.x)/w,(b.y-a.y)/h);auto x=(a.x+b.x-w*scale)/2,y=(a.y+b.y-h*scale)/2;
    d->AddImage((ImTextureID)(intptr_t)t,{x,y},{x+w*scale,y+h*scale});
}
}
SDL_Texture* loadLogo(SDL_Renderer* renderer,SDL_Window* window,const fs::path& f){
    auto bytes=readBytes(f,6*1024*1024);int w=0,h=0,n=0;
    auto rgba=stbi_load_from_memory(bytes.data(),int(bytes.size()),&w,&h,&n,4);
    if(!rgba)throw Error("O ícone do BoxEml está ilegível.");
    auto surface=SDL_CreateRGBSurfaceWithFormatFrom(rgba,w,h,32,w*4,SDL_PIXELFORMAT_RGBA32);
    SDL_Texture* t=nullptr;if(surface){SDL_SetWindowIcon(window,surface);t=SDL_CreateTextureFromSurface(renderer,surface);SDL_FreeSurface(surface);}
    stbi_image_free(rgba);if(!t)throw Error(SDL_GetError());
    SDL_SetTextureScaleMode(t,SDL_ScaleModeLinear);return t;
}
void drawBootScreen(SDL_Texture* logo,ImFont* f,const char* status,int done,int total){
    auto sz=ImGui::GetIO().DisplaySize;auto dl=ImGui::GetBackgroundDrawList();
    backdrop(dl,sz,12,23,43);float x=sz.x*.5f,h=std::min(sz.y*.36f,320.f);
    imageFit(dl,logo,{x-h/2,sz.y*.24f},{x+h/2,sz.y*.24f+h});
    center(dl,f,sz.y<650?32:40,x,sz.y*.60f,IM_COL32(231,244,250,255),"Box Emulator",sz.x*.9f);
    rail(dl,x,sz.y*.74f,std::min(420.f,sz.x*.55f),float(done)/total);
    center(dl,f,17,x,sz.y*.74f+14,IM_COL32(171,192,216,255),status,sz.x*.85f);
    center(dl,f,13,x,sz.y-38,IM_COL32(149,169,195,255),"Versão " BOXEML_VERSION,sz.x*.9f);
}
void App::drawLaunch(){
    auto g=store.find(launchId);if(!g)return;
    auto sz=ui::GetIO().DisplaySize;auto dl=ui::GetBackgroundDrawList();auto& sys=systemInfo(g->system);
    int r=30,b=48,green=31;
    if(g->system=="gba"||g->system=="ps2"){r=59;green=33;b=40;}
    if(g->system=="wii"||g->system=="nds"||g->system=="dsi"){r=19;green=40;b=50;}
    backdrop(dl,sz,r,green,b);
    float x=sz.x/2,cardH=std::min(290.f,sz.y*.37f),cardW=cardH*.73f,top=sz.y*.15f;
    ImVec2 a{x-cardW/2,top},z{x+cardW/2,top+cardH};
    dl->AddRectFilled({a.x+3,a.y+7},{z.x+3,z.y+7},IM_COL32(3,8,16,90),12);
    auto cover=thumbnail(store.cover(g->id));if(!cover)cover=thumbnail(store.remoteCover(g->id));
    if(!cover)cover=thumbnail(store.gameIcon(g->id));
    dl->AddRectFilled(a,z,IM_COL32(r+36,green+29,b+34,255),12);
    if(cover)imageFit(dl,cover,a,z);
    else{
        dl->AddRectFilledMultiColor({a.x+2,a.y+2},{z.x-2,z.y-2},IM_COL32(r+67,green+45,b+57,255),IM_COL32(r+59,green+38,b+45,255),IM_COL32(r+15,green+8,b+17,255),IM_COL32(r+24,green+13,b+19,255));
        dl->AddText(heading,22,{a.x+12,a.y+16},IM_COL32(241,244,250,255),sys.label);
        auto pos=heading->CalcTextSizeA(19,FLT_MAX,cardW-24,g->title.c_str());
        dl->PushClipRect(a,z,true);dl->AddText(heading,19,{a.x+12,std::max(a.y+52,z.y-pos.y-17)},IM_COL32(234,239,248,255),g->title.c_str(),nullptr,cardW-24);dl->PopClipRect();
    }
    float labelY=z.y+15;auto tag=font->CalcTextSizeA(13,FLT_MAX,0,sys.label);
    dl->AddRectFilled({x-tag.x/2-13,labelY-2},{x+tag.x/2+13,labelY+19},IM_COL32(16,23,41,240),10);
    center(dl,font,13,x,labelY,IM_COL32(225,239,246,255),sys.label,sz.x*.9f);
    center(dl,heading,30,x,labelY+34,IM_COL32(238,246,250,255),g->title,sz.x*.88f);
    constexpr const char* stages[]={"Verificando o jogo e o console","Preparando os arquivos de sistema","Inicializando o núcleo","Preparando áudio e controles","Iniciando a emulação"};
    center(dl,font,16,x,sz.y*.70f,IM_COL32(176,194,212,255),std::string("Núcleo ")+sys.core,sz.x*.9f);
    rail(dl,x,sz.y*.78f,std::min(440.f,sz.x*.56f),float(launchStep)/5);
    center(dl,font,15,x,sz.y*.78f+13,IM_COL32(210,222,234,255),(launchStep==4&&restoreAfterBoot)?"Restaurando o último estado":stages[std::min(launchStep,4u)],sz.x*.92f);
    ui::SetNextWindowPos({sz.x-18,sz.y-16},ImGuiCond_Always,{1,1});
    ui::Begin("##cancelar-abertura",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoSavedSettings);
    if(ui::Button("Cancelar (Esc)"))cancelLaunch();
    ui::End();
    launchPainted=true;
}
}
