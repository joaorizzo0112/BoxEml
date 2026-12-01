#include "app.hpp"
#include "video.hpp"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <cfloat>
#include <iomanip>
#include <sstream>
namespace ad {
namespace ui=ImGui;
namespace {
const ImVec4 muted{.58f,.60f,.66f,1},accent{.68f,.63f,1,1};
void caption(const std::string& text){ui::TextColored(muted,"%s",text.c_str());}
void wrapped(const std::string& text){ui::TextWrapped("%s",text.c_str());}
bool action(const char* text,ImVec2 size={0,32},bool primary=false){
    if(primary){ui::PushStyleColor(ImGuiCol_Button,{.59f,.55f,.91f,1});ui::PushStyleColor(ImGuiCol_Text,{.07f,.06f,.12f,1});}
    bool result=ui::Button(text,size);if(primary)ui::PopStyleColor(2);
    return result;
}

std::string displayTime(int64_t value){auto t=std::time_t(value);std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm,&t);
#else
    localtime_r(&t,&tm);
#endif
    std::ostringstream out;out<<std::put_time(&tm,"%d/%m/%Y %H:%M");return out.str();}
}
std::string App::shortcutLabel(ShortcutAction action)const{return hotkeyText(store.hotkeys[static_cast<size_t>(action)]);}
bool App::shortcutHeld(ShortcutAction action)const{
    if(padState.held==int(action)&&page==1&&!dialogMode&&!confirmation)return true;auto h=store.hotkeys[static_cast<size_t>(action)];unsigned modifiers=0;
    if(keyDown[SDL_SCANCODE_LCTRL]||keyDown[SDL_SCANCODE_RCTRL])modifiers|=1;
    if(keyDown[SDL_SCANCODE_LSHIFT]||keyDown[SDL_SCANCODE_RSHIFT])modifiers|=2;
    if(keyDown[SDL_SCANCODE_LALT]||keyDown[SDL_SCANCODE_RALT])modifiers|=4;
    return h.key>0&&h.key<SDL_NUM_SCANCODES&&keyDown[h.key]&&h.modifiers==modifiers;
}
void App::dispatchShortcut(ShortcutAction action){
    switch(action){
        case ShortcutAction::ScreenLayout:case ShortcutAction::ScreenSwap:
            if(page==1&&core.loaded()&&core.dualScreen()){
                core.updateView(action==ShortcutAction::ScreenLayout);
                notify(core.view.single?(core.view.bottomFirst?"Tela inferior":"Tela superior"):(core.view.bottomFirst?"Duas telas · inferior acima":"Duas telas · superior acima"));
            }
            break;
        case ShortcutAction::Fullscreen:toggleFullscreen();break;
        case ShortcutAction::Controls:editPad=false;captureAction=-1;page=13;break;
        case ShortcutAction::OpenRom:openRomPicker();break;
        case ShortcutAction::Library:page=core.loaded()?0:1;break;
        case ShortcutAction::Gallery:openGallery(core.gameId);break;
        case ShortcutAction::Statistics:page=9;break;
        default:if(!core.loaded()||page!=1)return;
            if(action==ShortcutAction::Pause){paused=!paused;if(audio)SDL_ClearQueuedAudio(audio);}
            if(action==ShortcutAction::SaveState)saveSlot(store.settings.slot);
            if(action==ShortcutAction::LoadState)loadSlot(store.settings.slot);
            if(action==ShortcutAction::Screenshot)screenshot();break;
    }
}
void App::shortcutSettings(){
    ui::TextColored(accent,"ATALHOS DO APLICATIVO");wrapped("Clique no atalho e pressione uma tecla ou combinação com Ctrl, Shift ou Alt. Escape cancela. Os atalhos são gerais e não mudam ao trocar de jogo.");
    if(ui::BeginTable("Atalhos",2,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH)){
        ui::TableSetupColumn("Ação");ui::TableSetupColumn("Atalho");ui::TableHeadersRow();
        for(size_t i=0;i<shortcutCount;i++){ui::PushID(int(i));ui::TableNextColumn();ui::AlignTextToFramePadding();ui::TextUnformatted(shortcutName(static_cast<ShortcutAction>(i)));ui::TableNextColumn();
            auto label=remapShortcut==int(i)?"Pressione o novo atalho...":hotkeyText(store.hotkeys[i]);
            if(action(label.c_str(),{265,30},remapShortcut==int(i))){remapShortcut=int(i);remap=remapPad=-1;keyDown.fill(false);}ui::PopID();}
        ui::EndTable();
    }
    ui::Dummy({0,8});if(action("Restaurar atalhos padrão",{260,34}))guarded([&]{store.resetHotkeys();remapShortcut=-1;keyDown.fill(false);notify("Atalhos padrão restaurados.");});
}
void App::openFolderPicker(){fileDialog("Importar pasta de jogos",5,[this](const fs::path& folder){importFolder(folder);});}
void App::importFolder(const fs::path& folder){folderImport.begin(folder);folderCompletionShown=false;page=11;}
void App::folderPanel(){
    ui::TextColored(accent,"IMPORTAR PASTA");wrapped(utf8(folderImport.directory));
    wrapped("As ROMs dos consoles integrados e os arquivos ZIP são procurados nas subpastas. Os jogos são identificados pelo conteúdo, sem duplicar ROMs já importadas. A importação não inicia um jogo.");
    ui::Dummy({0,12});ui::Text("Arquivos examinados: %zu · ROMs/ZIPs processados: %zu",folderImport.scanned,folderImport.files);
    ui::Text("Novos jogos: %zu · Já existentes: %zu · Falhas: %zu",folderImport.created,folderImport.duplicates,folderImport.failed);
    if(folderImport.active){ui::TextColored(accent,"Importando...");if(action("Cancelar importação",{230,34})){folderImport.cancel();folderCompletionShown=true;notify("Importação cancelada. Os jogos já adicionados foram mantidos.");}}
    else{caption(folderImport.canceled?"Importação cancelada.":"Importação concluída.");if(action("Voltar à biblioteca",{230,34},true))page=core.loaded()?0:1;}
    for(auto& error:folderImport.errors)wrapped(error);
}
void App::openGallery(std::string gameId){galleryFilter=std::move(gameId);galleryDirty=true;selectedShot.clear();page=8;}
void App::systemsPanel(){enginePanel();}
void App::gallery(){
    if(galleryDirty){galleryShots=store.screenshots();galleryDirty=false;}
    ui::TextColored(accent,"GALERIA DE CAPTURAS");ui::SetNextItemWidth(410);
    std::string title="Todos os jogos";if(auto g=store.find(galleryFilter))title=g->title;
    if(ui::BeginCombo("##jogo da galeria",title.c_str())){
        if(ui::Selectable("Todos os jogos",galleryFilter.empty()))galleryFilter.clear();
        for(auto& g:store.games)if(ui::Selectable(g.title.c_str(),galleryFilter==g.id))galleryFilter=g.id;
        ui::EndCombo();}
    ui::SameLine();if(action("Atualizar",{130,32}))galleryDirty=true;
    std::vector<Shot> shown;for(auto& s:galleryShots)if(galleryFilter.empty()||s.gameId==galleryFilter)shown.push_back(s);
    caption(std::to_string(shown.size())+" captura(s). As imagens originais não são alteradas pelos filtros de exibição.");
    if(shown.empty())wrapped("Nenhuma captura encontrada. Durante um jogo, use "+shortcutLabel(ShortcutAction::Screenshot)+" ou Ferramentas > Capturar imagem.");
    int columns=std::max(1,int(ui::GetContentRegionAvail().x/250));
    if(!shown.empty()&&ui::BeginTable("Capturas",columns)){
        for(auto& shot:shown){ui::TableNextColumn();ui::PushID(utf8(shot.file).c_str());if(ui::BeginChild("Captura",{0,280},ImGuiChildFlags_Borders|ImGuiChildFlags_AlwaysUseWindowPadding,ImGuiWindowFlags_NoScrollbar)){
            float width=ui::GetContentRegionAvail().x;auto texture=thumbnail(shot.file);
            int tw=3,th=2;if(texture)SDL_QueryTexture(texture,nullptr,nullptr,&tw,&th);float imageWidth=std::min(width,145.f*tw/std::max(1,th)),left=ui::GetCursorPosX();ui::SetCursorPosX(left+(width-imageWidth)/2);
            if(texture)ui::Image((ImTextureID)(intptr_t)texture,{imageWidth,imageWidth*th/std::max(1,tw)});else ui::Dummy({imageWidth,imageWidth*th/std::max(1,tw)});ui::SetCursorPosX(left);
            ui::BeginChild("Título",{0,38},ImGuiChildFlags_None,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);ui::TextWrapped("%s",shot.title.c_str());ui::EndChild();if(ui::IsItemHovered())ui::SetTooltip("%s",shot.title.c_str());caption(shot.date);
            if(action("Ver",{45,30})){selectedShot=shot.file;ui::OpenPopup("Visualizar captura");}
            ui::SameLine();if(action("Exportar",{88,30}))fileDialog("Exportar captura PNG",6,[this,file=shot.file](const fs::path& out){store.exportShot(file,out);notify("Captura exportada.");},utf8(shot.file.filename()));
            ui::SameLine();if(action("Excluir",{74,30}))ask("Excluir esta captura da galeria? A ROM e os saves serão mantidos.",[this,file=shot.file]{store.deleteShot(file);invalidateImage(file);galleryDirty=true;notify("Captura excluída.");});
            ui::SetNextWindowSize({std::min({780.f,ui::GetIO().DisplaySize.x-32,(ui::GetIO().DisplaySize.y-110)*1.5f}),0},ImGuiCond_Appearing);
            if(ui::BeginPopupModal("Visualizar captura",nullptr,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings)){
                if(selectedShot.empty()){ui::CloseCurrentPopup();}
                else{if(auto image=thumbnail(selectedShot)){int tw=1,th=1;SDL_QueryTexture(image,nullptr,nullptr,&tw,&th);float w=std::min(ui::GetContentRegionAvail().x,(ui::GetIO().DisplaySize.y-130)*float(tw)/std::max(1,th));ui::Image((ImTextureID)(intptr_t)image,{w,w*th/std::max(1,tw)});}if(action("Fechar captura",{180,32})){selectedShot.clear();ui::CloseCurrentPopup();}}
                ui::EndPopup();
            }
            }ui::EndChild();ui::PopID();
        }ui::EndTable();
    }
}
void App::statisticsPanel(){
    const auto& stats=store.statistics();ui::TextColored(accent,"ESTATÍSTICAS DE SESSÕES");
    double libraryTotal=0,recorded=0;for(auto& g:store.games)libraryTotal+=g.seconds;for(auto& p:stats["byGame"].items())recorded+=p.value().get<double>();
    auto count=stats.value("count",uint64_t(0));ui::Text("Tempo total na biblioteca: %s",duration(libraryTotal).c_str());ui::Text("Sessões registradas: %llu · Duração média: %s",static_cast<unsigned long long>(count),duration(count?recorded/count:0).c_str());
    caption("O histórico diário começa na versão 0.5.0. O tempo total das versões anteriores foi preservado.");
    std::array<float,14> minutes{};std::array<std::string,14> days{};auto now=std::time(nullptr);std::tm today{};
#ifdef _WIN32
    localtime_s(&today,&now);
#else
    localtime_r(&now,&today);
#endif
    for(int i=0;i<14;i++){auto date=today;date.tm_hour=12;date.tm_min=date.tm_sec=0;date.tm_mday-=13-i;days[i]=calendarDay(std::mktime(&date));minutes[i]=float(stats["days"].value(days[i],0.)/60.);}
    ui::PushStyleColor(ImGuiCol_PlotHistogram,accent);float chartW=ui::GetContentRegionAvail().x;
    ui::PlotHistogram("##tempo por dia",minutes.data(),14,0,"Últimos 14 dias · minutos",0,FLT_MAX,{chartW,140});
    if(ui::IsItemHovered()){auto mouse=ui::GetIO().MousePos.x-ui::GetItemRectMin().x;int day=std::clamp(int(mouse/std::max(1.f,chartW)*14),0,13);ui::SetTooltip("%s · %s",days[day].c_str(),duration(minutes[day]*60).c_str());}ui::PopStyleColor();
    ui::Separator();ui::TextUnformatted("Jogos mais utilizados");std::vector<const Game*> ordered;for(auto& g:store.games)ordered.push_back(&g);std::sort(ordered.begin(),ordered.end(),[](auto a,auto b){return a->seconds>b->seconds;});
    if(ui::BeginTable("Tempo por jogo",3,ImGuiTableFlags_RowBg)){ui::TableSetupColumn("Jogo");ui::TableSetupColumn("Tempo total");ui::TableSetupColumn("Registrado desde 0.5.0");ui::TableHeadersRow();for(auto g:ordered){ui::TableNextColumn();ui::TextUnformatted(g->title.c_str());ui::TableNextColumn();ui::TextUnformatted(duration(g->seconds).c_str());ui::TableNextColumn();ui::TextUnformatted(duration(stats["byGame"].value(g->id,0.)).c_str());}ui::EndTable();}
    ui::Separator();ui::TextUnformatted("Sessões recentes");auto& sessions=stats["sessions"];int shown=0;
    if(ui::BeginTable("Sessões",3,ImGuiTableFlags_RowBg)){ui::TableSetupColumn("Início");ui::TableSetupColumn("Jogo");ui::TableSetupColumn("Tempo ativo");ui::TableHeadersRow();for(auto it=sessions.rbegin();it!=sessions.rend()&&shown<20;++it){double seconds=it->value("seconds",0.);if(seconds<=0)continue;shown++;auto id=it->value("gameId",std::string());auto game=store.find(id);std::string title=game?game->title:stats["names"].value(id,std::string("Jogo removido"));ui::TableNextColumn();ui::TextUnformatted(displayTime(it->value("started",int64_t(0))).c_str());ui::TableNextColumn();ui::TextUnformatted(title.c_str());ui::TableNextColumn();ui::TextUnformatted(duration(seconds).c_str());}ui::EndTable();}
    if(!shown)caption("As sessões aparecerão aqui depois de jogar.");
}
void App::gamepadMonitor(){
    ui::Separator();ui::TextColored(accent,"TESTE DE CONTROLE E ZONA MORTA");
    int dead=store.settings.deadZone;ui::SetNextItemWidth(320);if(ui::SliderInt("Zona morta do analógico",&dead,1000,30000,"%d / 32767")){store.settings.deadZone=dead;if(ui::IsItemDeactivatedAfterEdit())guarded([&]{store.save();});}if(ui::IsItemDeactivatedAfterEdit())guarded([&]{store.save();});
    caption(std::to_string(int(std::lround(store.settings.deadZone*100./32767)))+"% · Valor lembrado no perfil do jogo. O direcional digital não é afetado.");
    if(action("Restaurar zona morta",{230,32}))guarded([&]{store.settings.deadZone=12000;store.save();});
    if(!controller){caption("Conecte um controle reconhecido pela SDL para visualizar seus comandos.");return;}
    int x=SDL_GameControllerGetAxis(controller,SDL_CONTROLLER_AXIS_LEFTX),y=SDL_GameControllerGetAxis(controller,SDL_CONTROLLER_AXIS_LEFTY);
    ui::Text("Analógico esquerdo: X %d · Y %d",x,y);auto origin=ui::GetCursorScreenPos();auto d=ui::GetWindowDrawList();ImVec2 center{origin.x+64,origin.y+64};float zone=store.settings.deadZone/32767.f*56;
    d->AddRectFilled(origin,{origin.x+128,origin.y+128},IM_COL32(20,23,35,255),7);d->AddCircle(center,56,IM_COL32(92,95,121,255),48,1);d->AddRectFilled({center.x-zone,center.y-zone},{center.x+zone,center.y+zone},IM_COL32(135,122,220,65));d->AddLine({center.x-56,center.y},{center.x+56,center.y},IM_COL32(80,82,104,255));d->AddLine({center.x,center.y-56},{center.x,center.y+56},IM_COL32(80,82,104,255));d->AddCircleFilled({center.x+std::clamp(x/32767.f,-1.f,1.f)*56,center.y+std::clamp(y/32767.f,-1.f,1.f)*56},5,analogDirections(x,y,store.settings.deadZone)?IM_COL32(96,222,180,255):IM_COL32(181,165,245,255));ui::Dummy({128,128});
    
    if(ui::BeginTable("Botões em tempo real",4)){for(int i=0;i<SDL_CONTROLLER_BUTTON_MAX;i++){ui::TableNextColumn();auto name=SDL_GameControllerGetStringForButton(static_cast<SDL_GameControllerButton>(i));bool down=SDL_GameControllerGetButton(controller,static_cast<SDL_GameControllerButton>(i));ui::TextColored(down?ImVec4(.4,.9,.7,1):muted,"%s: %s",name?name:"Botão",down?"pressionado":"solto");}ui::EndTable();}
}
void App::updateColorPreview(){
    if(!core.loaded())return;unsigned factor=presentationFilter(store.settings.filter,core.width,core.height,modern(core.systemId)&&store.settings.efficientPresentation)==3?4:1,w=core.width*factor,h=core.height*factor;
    bool rebuild=!colorPreviewTexture||w!=previewWidth||h!=previewHeight;
    if(rebuild){if(colorPreviewTexture)SDL_DestroyTexture(colorPreviewTexture);colorPreviewTexture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,w,h);previewWidth=w;previewHeight=h;}
    if(!colorPreviewTexture)throw Error(SDL_GetError());
    if(rebuild||previewFrame!=core.frame||previewColors!=colorDraft||previewFilter!=store.settings.filter||previewStrength!=store.settings.smoothing){auto pixels=tuneColors(core.pixels,colorDraft);if(factor==4)pixels=smooth4(pixels,core.width,core.height,store.settings.smoothing);SDL_UpdateTexture(colorPreviewTexture,nullptr,pixels.data(),w*4);previewFrame=core.frame;previewColors=colorDraft;previewFilter=store.settings.filter;previewStrength=store.settings.smoothing;}
    SDL_SetTextureScaleMode(colorPreviewTexture,store.settings.filter==1||store.settings.filter==3?SDL_ScaleModeLinear:SDL_ScaleModeNearest);
}
void App::colorSettings(){
    if(!colorDraftActive){colorDraft=store.settings.colors;colorDraftActive=true;previewFrame=UINT64_MAX;}
    ui::TextColored(accent,"AJUSTES DE CORES");wrapped("Compare a prévia com a imagem original. As alterações só entram no jogo ao clicar em Aplicar cores.");
    ui::SetNextItemWidth(320);ui::SliderInt("Brilho",&colorDraft.brightness,-50,50,"%d");
    ui::SetNextItemWidth(320);ui::SliderInt("Contraste",&colorDraft.contrast,50,150,"%d%%");
    ui::SetNextItemWidth(320);ui::SliderInt("Saturação",&colorDraft.saturation,0,200,"%d%%");
    ui::SetNextItemWidth(320);ui::SliderInt("Temperatura",&colorDraft.temperature,-100,100,"%d");
    if(action("Aplicar cores",{165,32},true))guarded([&]{store.settings.colors=boundedColors(colorDraft);store.save();notify("Cores aplicadas ao perfil.");});ui::SameLine();
    if(action("Descartar prévia",{165,32}))colorDraft=store.settings.colors;ui::SameLine();if(action("Prévia neutra",{145,32}))colorDraft={};
    caption(core.loaded()?"Perfil deste jogo. Os dados da ROM, os saves e as conquistas não são alterados.":"Padrão para novos jogos. Abra um jogo para ver a comparação.");
    
    if(core.loaded()&&originalTexture){updateColorPreview();float w=std::min({330.f,(ui::GetContentRegionAvail().x-15)/2,200.f*core.aspectRatio}),h=w/core.aspectRatio;ui::BeginGroup();caption("Original");ui::Image((ImTextureID)(intptr_t)originalTexture,{w,h});ui::EndGroup();ui::SameLine();ui::BeginGroup();caption("Prévia do filtro e cores");ui::Image((ImTextureID)(intptr_t)colorPreviewTexture,{w,h});ui::EndGroup();}
}
}
