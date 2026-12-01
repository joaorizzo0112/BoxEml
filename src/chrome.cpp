#include "app.hpp"
#include <algorithm>
#include <cmath>

namespace ad {
namespace ui=ImGui;
namespace {
const ImVec4 accent{.65f,.61f,.98f,1},muted{.58f,.60f,.65f,1};

bool action(const char* label,ImVec2 size={0,30},bool primary=false){
    if(primary){ui::PushStyleColor(ImGuiCol_Button,{.59f,.55f,.91f,1});ui::PushStyleColor(ImGuiCol_ButtonHovered,{.70f,.66f,1.f,1});ui::PushStyleColor(ImGuiCol_ButtonActive,{.54f,.50f,.85f,1});ui::PushStyleColor(ImGuiCol_Text,{.07f,.06f,.12f,1});}
    bool hit=ui::Button(label,size);if(primary)ui::PopStyleColor(4);return hit;
}
bool item(const char* label,const char* shortcut=nullptr,bool selected=false,bool enabled=true){bool hit=ui::MenuItem(label,shortcut,selected,enabled);return hit;}
bool menu(const char* label,bool enabled=true){bool open=ui::BeginMenu(label,enabled);return open;}
void hint(const char* text){if(ui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))ui::SetTooltip("%s",text);}
void caption(const char* s){ui::TextColored(muted,"%s",s);}
std::string lower(std::string s){std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return std::tolower(c);});return s;}
}

void App::toggleFullscreen(){
    bool next=!fullscreen;
    if(SDL_SetWindowFullscreen(window,next?SDL_WINDOW_FULLSCREEN_DESKTOP:0)!=0){notify(SDL_GetError(),true);return;}
    fullscreen=next;
}
void App::openRomPicker(){fileDialog("Abrir ROM",1,[this](const fs::path& p){import(p);});}
void App::playDemo(){
    auto ids=store.importFile(base/"assets/NeonField.gba");
    if(auto g=store.find(ids.front()))g->title="Neon Field - Demo";
    start(ids.front());
}
void App::recentGames(){
    std::vector<Game*> recent;for(auto& g:store.games)if(g.lastPlayed>0)recent.push_back(&g);
    std::sort(recent.begin(),recent.end(),[](auto a,auto b){return a->lastPlayed>b->lastPlayed;});
    if(recent.empty())ui::TextDisabled("Nenhum jogo recente");
    for(size_t i=0;i<std::min(size_t(8),recent.size());i++){
        auto* g=recent[i];ui::PushID(g->id.c_str());
        if(item(g->title.c_str(),nullptr,g->id==core.gameId))guarded([&,id=g->id]{start(id);});
        ui::PopID();
    }
}
void App::menus(){
    if(!ui::BeginMenuBar())return;
    if(menu("Arquivo")){
        if(item("Abrir ROM...",shortcutLabel(ShortcutAction::OpenRom).c_str()))openRomPicker();
        if(item("Importar pasta..."))openFolderPicker();
        if(menu("Recentes")){recentGames();ui::EndMenu();}
        if(item("Biblioteca",shortcutLabel(ShortcutAction::Library).c_str()))page=core.loaded()?0:1;
        ui::Separator();
        if(item("Jogar demonstração"))guarded([&]{playDemo();});
        if(item("Fechar jogo",nullptr,false,core.loaded()))guarded([&]{stop();page=1;});
        ui::Separator();if(item("Sair","Alt+F4"))quit=true;ui::EndMenu();
    }
    if(menu("Emulação")){
        if(item(paused?"Retomar":"Pausar",shortcutLabel(ShortcutAction::Pause).c_str(),false,core.loaded())){paused=!paused;if(audio)SDL_ClearQueuedAudio(audio);}
        if(item("Reiniciar jogo",nullptr,false,core.loaded()))ask("Reiniciar o jogo? O progresso posterior ao último save pode ser perdido.",[&]{core.reset();resetRewind();});
        ui::Separator();
        if(item("Salvar estado",shortcutLabel(ShortcutAction::SaveState).c_str(),false,core.loaded()))guarded([&]{saveSlot(store.settings.slot);});
        if(item("Carregar estado",shortcutLabel(ShortcutAction::LoadState).c_str(),false,core.loaded()&&(fs::exists(store.state(core.gameId,store.settings.slot))||core.hasLegacySlot(store.settings.slot))))guarded([&]{loadSlot(store.settings.slot);});
        if(item("Salvamentos"))page=2;
        if(core.loaded()&&core.systemId=="ps1"&&core.diskCount()>1&&item("Discos do jogo")){page=16;experienceTab=2;}
        if(core.loaded()&&core.systemId=="fds"&&item("Trocar lado do disco",nullptr,false,core.diskCount()>1))guarded([&]{core.nextDisk();resetRewind();notify("Lado do disco alterado.");});
        if(menu("Slot de estado")){for(int i=1;i<=9;i++)if(item(("Slot "+std::to_string(i)).c_str(),nullptr,store.settings.slot==i)){store.settings.slot=i;guarded([&]{store.save();});}ui::EndMenu();}
        ui::Separator();
        if(item("Acelerar",shortcutLabel(ShortcutAction::FastForward).c_str(),fastForward,core.loaded()))fastForward=!fastForward;
        if(menu("Velocidade")){for(int speed:{2,4,8})if(item((std::to_string(speed)+"×").c_str(),nullptr,store.settings.speed==speed)){store.settings.speed=speed;guarded([&]{store.save();});}ui::EndMenu();}
        if(item("Permitir rebobinar",shortcutLabel(ShortcutAction::Rewind).c_str(),store.settings.rewind)){store.settings.rewind=!store.settings.rewind;resetRewind();guarded([&]{store.save();});}
        ui::EndMenu();
    }
    if(menu("Vídeo")){
        if(item("Tela cheia",shortcutLabel(ShortcutAction::Fullscreen).c_str(),fullscreen))toggleFullscreen();
        if(item("Experiência e efeitos de tela")){page=16;experienceTab=3;}
        if(menu("Tamanho da imagem")){
            const char* names[]={"Ajustar à tela (proporção original)","Pixel perfeito","Preencher toda a tela"};
            for(int i=0;i<3;i++)if(item(names[i],nullptr,store.settings.videoMode==i))setVideoMode(i);
            ui::EndMenu();
        }
        if(menu("Tamanho da janela")){for(int width:{720,960,1440})if(item((std::to_string(width)+"×"+std::to_string(int(width/(core.loaded()?core.aspectRatio:1.5f)))).c_str()))setGameSize(width);ui::EndMenu();}
        if(menu("Filtro de imagem")){const char* filters[]={"Pixels nítidos","Suavização bilinear","Linhas de tela (LCD)","Suavizar contornos 4×"};
            for(int i=0;i<4;i++)if(item(filters[i],nullptr,store.settings.filter==i)){store.settings.filter=i;guarded([&]{store.save();});}ui::EndMenu();}
        if(core.loaded()&&core.dualScreen()){
            if(item("Duas telas / tela única",shortcutLabel(ShortcutAction::ScreenLayout).c_str()))guarded([&]{core.updateView(true);});
            if(item("Alternar tela superior / inferior",shortcutLabel(ShortcutAction::ScreenSwap).c_str()))guarded([&]{core.updateView(false);});
        }
        if(item("Indicador de desempenho",nullptr,store.settings.showPerformance)){store.settings.showPerformance=!store.settings.showPerformance;guarded([&]{store.save();});}
        if(item("Imagem e prévia..."))page=4;
        ui::EndMenu();
    }
    if(menu("Áudio")){
        if(item(store.settings.volume?"Silenciar":"Ativar som")){store.settings.volume=store.settings.volume?0:70;guarded([&]{store.save();});}
        ui::SetNextItemWidth(190);bool changed=ui::SliderInt("Volume",&store.settings.volume,0,100,"%d%%");if(changed)guarded([&]{store.save();});ui::EndMenu();
    }
    if(menu("Ferramentas")){
        if(item("Experiência, fluidez e backup"))page=16;
        if(item("Controles",shortcutLabel(ShortcutAction::Controls).c_str())){editPad=false;captureAction=-1;page=13;}
        if(item("Cheats",nullptr,false,core.loaded()&&core.systemId=="gba"))needDialog=true;
        if(item("Capturar imagem",shortcutLabel(ShortcutAction::Screenshot).c_str(),false,core.loaded()))guarded([&]{screenshot();});
        if(core.loaded()&&graphicsSupported(core.systemId)&&item("Gráficos do jogo")){managingId=core.gameId;page=15;}
        ui::Separator();if(item("Configurações"))page=4;
        if(item("RetroAchievements"))page=6;
        if(item("Sistemas e BIOS")){pending.clear();page=12;}
        
        if(item("Galeria de capturas",shortcutLabel(ShortcutAction::Gallery).c_str()))openGallery(core.gameId);
        if(item("Estatísticas",shortcutLabel(ShortcutAction::Statistics).c_str()))page=9;
        if(item("Atalhos do aplicativo"))page=10;
        if(item("Abrir pasta de dados"))openData();ui::EndMenu();
    }
    if(menu("Ajuda")){
        if(item("Atalhos e controles",shortcutLabel(ShortcutAction::Controls).c_str())){editPad=false;captureAction=-1;page=13;}
        if(item("Sobre o aplicativo"))page=5;ui::EndMenu();
    }
    ui::EndMenuBar();
}
void App::footer(){
    ui::PushStyleColor(ImGuiCol_ChildBg,{.105f,.109f,.125f,1});
    ui::BeginChild("Barra do jogador",{0,56},ImGuiChildFlags_None,ImGuiWindowFlags_NoScrollbar);
    auto p=ui::GetWindowPos();ui::GetWindowDrawList()->AddLine(p,{p.x+ui::GetWindowWidth(),p.y},IM_COL32(50,51,60,255));
    ui::SetCursorPos({12,12});ui::BeginDisabled(!core.loaded());
    if(action(paused?"Retomar":"Pausar",{96,32},true)){paused=!paused;if(audio)SDL_ClearQueuedAudio(audio);}hint(shortcutLabel(ShortcutAction::Pause).c_str());
    ui::SameLine(0,8);if(action("Salvar",{80,32}))guarded([&]{saveSlot(store.settings.slot);});hint(shortcutLabel(ShortcutAction::SaveState).c_str());
    ui::SameLine(0,6);ui::BeginDisabled(!(fs::exists(store.state(core.gameId,store.settings.slot))||core.hasLegacySlot(store.settings.slot)));
    if(action("Carregar",{94,32}))guarded([&]{loadSlot(store.settings.slot);});hint(shortcutLabel(ShortcutAction::LoadState).c_str());ui::EndDisabled();
    ui::SameLine(0,10);ui::SetNextItemWidth(98);
    if(ui::BeginCombo("##slot",("Slot "+std::to_string(store.settings.slot)).c_str())){
        for(int i=1;i<=9;i++)if(ui::Selectable(std::to_string(i).c_str(),store.settings.slot==i)){store.settings.slot=i;guarded([&]{store.save();});}ui::EndCombo();}
    ui::EndDisabled();
    float x=ui::GetWindowWidth()-280;ui::SameLine(std::max(422.f,x));
    ui::AlignTextToFramePadding();caption("Som");ui::SameLine(0,8);ui::SetNextItemWidth(113);
    ui::SliderInt("##volume compacto",&store.settings.volume,0,100,"%d%%");if(ui::IsItemDeactivatedAfterEdit())guarded([&]{store.save();});
    ui::SameLine(0,14);ui::BeginDisabled(!core.loaded());
    bool fast=fastForward||shortcutHeld(ShortcutAction::FastForward);auto speed=fast?std::to_string(store.settings.speed)+"×":"1×";
    if(action(speed.c_str(),{78,32},fast))fastForward=!fast;
    hint(("Alternar aceleração "+std::to_string(store.settings.speed)+"×; segure "+shortcutLabel(ShortcutAction::FastForward)+" para acelerar temporariamente").c_str());ui::EndDisabled();
    ui::EndChild();ui::PopStyleColor();
}
void App::player(){
    if(experience.tvMode&&page==0){library();return;}
    if(core.loaded()){drawScreen(ui::GetContentRegionAvail());return;}
    library();
}
void App::draw(){
    ui::GetIO().FontGlobalScale=experience.tvMode?1.25f:1.f;
    if(backupJob.valid()){backupScreen();return;}
    if(!launchId.empty()){drawLaunch();return;}
    auto& io=ui::GetIO();ui::SetNextWindowPos({0,0});ui::SetNextWindowSize(io.DisplaySize);
    ui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});ui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{8,0});
    auto flags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBringToFrontOnFocus;
    if(!fullscreen)flags|=ImGuiWindowFlags_MenuBar;
    ui::Begin("Box Emulator",nullptr,flags);
    if(!fullscreen)menus();
    if(page!=4)colorDraftActive=false;
    float reserve=fullscreen?0:56;float height=std::max(1.f,ui::GetContentRegionAvail().y-reserve);
    ui::PushStyleColor(ImGuiCol_ChildBg,core.loaded()?ImVec4(0,0,0,1):ImVec4(.065f,.068f,.079f,1));
    ui::BeginChild("Área de jogo",{0,height},ImGuiChildFlags_None,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
    player();ui::EndChild();ui::PopStyleColor();
    if(!fullscreen)footer();ui::End();ui::PopStyleVar(2);
    if(fullscreen && core.loaded()&&page==1&&(paused||focusPause||io.MousePos.y>io.DisplaySize.y-80)){
        ui::SetNextWindowPos({io.DisplaySize.x/2,io.DisplaySize.y-12},ImGuiCond_Always,{.5f,1});ui::SetNextWindowBgAlpha(.96f);
        ui::Begin("Controles de tela cheia",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings);
        if(action(paused?"Retomar":"Pausar",{106,32},true))paused=!paused;
        ui::SameLine();if(action("Sair da tela cheia",{188,32}))toggleFullscreen();
        ui::SameLine();if(action("Biblioteca",{130,32}))page=0;ui::SameLine();if(action("Experiência",{140,32}))page=16;ui::End();
    }
    panels();dialogs();discDialog();recoveryDialog();
    if(needDialog){needDialog=false;ui::OpenPopup("Cheats");}cheats();performanceOverlay();toast();
}
void App::panels(){
    if(page==1||(experience.tvMode&&page==0))return;
    const char* names[]={"Biblioteca","","Salvamentos","Controles","Configurações","Sobre o aplicativo","RetroAchievements","Detalhes do jogo","Galeria de capturas","Estatísticas","Atalhos do aplicativo","Importação de pasta","Sistemas e BIOS","Controle","Sistemas e BIOS","Gráficos do jogo","Experiência, fluidez e backup"};
    auto name=std::string(names[page])+"###FerramentasModal";
    if(dialogMode || confirmation || needDialog || ui::IsPopupOpen("Cheats"))return;
    ui::OpenPopup(name.c_str());
    ui::SetNextWindowSize({std::min(850.f,ui::GetIO().DisplaySize.x-32),std::min(650.f,ui::GetIO().DisplaySize.y-40)},ImGuiCond_Appearing);
    ui::SetNextWindowPos({ui::GetIO().DisplaySize.x/2,ui::GetIO().DisplaySize.y/2},ImGuiCond_Appearing,{.5f,.5f});
    bool open=true;
    if(ui::BeginPopupModal(name.c_str(),&open,ImGuiWindowFlags_NoSavedSettings)){
        if(closePanel){closePanel=false;page=1;remap=remapPad=remapShortcut=captureAction=-1;editPad=false;ui::CloseCurrentPopup();ui::EndPopup();return;}
        ui::BeginChild(("Conteúdo do painel##"+std::to_string(page)).c_str(),{0,-46},ImGuiChildFlags_None);
        switch(page){case 0:library();break;case 2:states();break;case 3:controls();break;case 4:settings();break;case 5:about();break;case 6:accountPanel();break;case 7:gameDetails();break;case 8:gallery();break;case 9:statisticsPanel();break;case 10:shortcutSettings();break;case 11:folderPanel();break;case 12:systemsPanel();break;case 13:padPanel();break;case 14:enginePanel();break;case 15:graphicsSettings();break;case 16:experiencePanel();break;}
        ui::EndChild();ui::Separator();if(page==1||(experience.tvMode&&page==0))ui::CloseCurrentPopup();
        if(action("Fechar painel",{136,32})){page=1;remap=remapPad=remapShortcut=captureAction=-1;editPad=false;ui::CloseCurrentPopup();}ui::EndPopup();
    }
    if(!open){page=1;remap=remapPad=remapShortcut=captureAction=-1;editPad=false;}
}
void App::setVideoMode(int mode){
    auto apply=[this,mode]{store.settings.videoMode=mode;store.settings.integerScale=mode==1;guarded([&]{store.save();});};
    if(mode==2)ask("Preencher a tela estica a imagem e altera a proporção dos personagens. Continuar?",apply);else apply();
}
void App::setGameSize(int width){
    if(fullscreen)toggleFullscreen();
    SDL_Rect desktop{};int display=SDL_GetWindowDisplayIndex(window);int top=0,left=0,bottom=0,right=0;SDL_GetWindowBordersSize(window,&top,&left,&bottom,&right);
    int w=std::max(800,width),h=int(width/(core.loaded()?core.aspectRatio:1.5f))+56+int(ui::GetFrameHeight());
    if(SDL_GetDisplayUsableBounds(display,&desktop)==0){w=std::min(w,std::max(800,desktop.w-left-right));h=std::min(h,std::max(600,desktop.h-top-bottom));}
    SDL_RestoreWindow(window);SDL_SetWindowSize(window,w,std::max(600,h));SDL_SetWindowPosition(window,SDL_WINDOWPOS_CENTERED_DISPLAY(display),SDL_WINDOWPOS_CENTERED_DISPLAY(display));
    store.settings.windowImageWidth=width;setVideoMode(0);notify("Janela ajustada ao tamanho escolhido e ao espaço disponível no monitor.");
}
void App::videoSettings(){
    if(!ui::BeginTabBar("Opções de imagem"))return;
    bool imageTab=ui::BeginTabItem("Imagem");if(imageTab){
    ui::TextColored(accent,"IMAGEM E TAMANHO");ui::Separator();ui::Dummy({0,4});
    const char* modes[]={"Ajustar à tela (proporção original)","Pixel perfeito","Preencher toda a tela"};
    ui::SetNextItemWidth(300);int mode=store.settings.videoMode;if(ui::Combo("Tamanho da imagem",&mode,modes,3))setVideoMode(mode);
    if(store.settings.videoMode==2)ui::TextWrapped("A imagem está esticada para ocupar toda a área disponível.");
    for(int width:{720,960,1440}){ui::PushID(width);if(action((std::to_string(width)+"×"+std::to_string(int(width/(core.loaded()?core.aspectRatio:1.5f)))).c_str(),{130,30}))setGameSize(width);ui::PopID();ui::SameLine();}ui::NewLine();
    caption("Tamanhos da imagem em janela; limitados ao espaço disponível no monitor.");
    const char* filters[]={"Pixels nítidos","Suavização bilinear","Linhas de tela (LCD)","Suavizar contornos 4×"};
    ui::SetNextItemWidth(300);if(ui::Combo("Filtro de imagem",&store.settings.filter,filters,4))guarded([&]{store.save();});
    ui::BeginDisabled(store.settings.filter!=3);ui::SetNextItemWidth(300);ui::SliderInt("Intensidade",&store.settings.smoothing,0,100,"%d%%");if(ui::IsItemDeactivatedAfterEdit())guarded([&]{store.save();});ui::EndDisabled();
    caption("Contornos 4× amplia a imagem a 960×640 antes de ajustá-la à janela. Não altera a ROM.");
    if(core.loaded()&&frameTexture&&originalTexture){
        ui::Dummy({0,4});float width=std::min(300.f,(ui::GetContentRegionAvail().x-12)/2);float height=width/core.aspectRatio;
        ui::BeginGroup();caption("Original");ui::Image((ImTextureID)(intptr_t)originalTexture,{width,height});ui::EndGroup();ui::SameLine();
        ui::BeginGroup();caption("Filtro atual");ui::Image((ImTextureID)(intptr_t)frameTexture,{width,height});ui::EndGroup();
    }else caption("Abra um jogo para comparar a imagem original com o filtro.");
    if(action(fullscreen?"Sair da tela cheia":"Entrar em tela cheia",{230,32}))toggleFullscreen();
    ui::Dummy({0,8});ui::EndTabItem();}
    bool colorsTab=ui::BeginTabItem("Cores");if(colorsTab){colorSettings();ui::EndTabItem();}
    ui::EndTabBar();
}

}
