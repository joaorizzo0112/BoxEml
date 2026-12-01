#include "app.hpp"
#include "firmware.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
namespace ad {
namespace ui=ImGui;
void App::saveExperience(){writeJson(store.root/"experience.json",{{"tvMode",experience.tvMode},{"vsync",experience.vsync}});}
void App::setVsync(bool enabled){
    if(SDL_RenderSetVSync(renderer,enabled?1:0)!=0&&(enabled||vsyncApplied))throw Error("VSync indisponível neste renderizador: "+std::string(SDL_GetError()));
    vsyncApplied=enabled;experience.vsync=enabled;saveExperience();
}
void App::sampleCore(double ms){frameHistory.addCore(ms);quality.addFrame(ms);}
void App::screenLayouts(const Game& game){
    if(game.system!="nds"&&game.system!="dsi"&&game.system!="3ds"&&game.system!="n3ds")return;
    if(!ui::CollapsingHeader("Disposição das duas telas",ImGuiTreeNodeFlags_DefaultOpen))return;
    auto file=sessionDir(store,game)/"profile.json";auto prefs=readJson(file,json::object());int layout=std::clamp(prefs.value("screenLayout",0),0,2);
    const char* names[]={"Vertical","Horizontal","Principal com secundária no canto"};
    if(ui::Combo("Disposição",&layout,names,3))guarded([&]{
        if(core.loaded()&&core.gameId==game.id)core.setScreenLayout(layout);
        else{prefs["screenLayout"]=layout;writeJson(file,prefs);}
    });
    ui::TextWrapped("A disposição fica salva neste jogo. Os atalhos de alternar tela principal e mostrar uma só tela continuam disponíveis. O toque acompanha a tela inferior.");
    if(core.loaded()&&core.gameId==game.id){
        if(ui::Button("Alternar tela principal"))guarded([&]{core.updateView(false);});ui::SameLine();
        if(ui::Button("Uma tela / duas telas"))guarded([&]{core.updateView(true);});
    }
}
void App::discGroup(const Game& game){
    if(!ui::CollapsingHeader("Discos do jogo",ImGuiTreeNodeFlags_DefaultOpen))return;
    bool active=core.loaded()&&core.gameId==game.id;
    if(active&&core.diskCount()>1){
        ui::Text("Disco ativo: %u de %u",core.diskIndex()+1,core.diskCount());
        int selected=int(core.diskIndex());if(ui::BeginCombo("Trocar disco",("Disco "+std::to_string(selected+1)).c_str())){
            for(unsigned i=0;i<core.diskCount();++i)if(ui::Selectable(("Disco "+std::to_string(i+1)).c_str(),i==unsigned(selected)))guarded([&,i]{core.selectDisk(i);resetRewind();notify("Disco "+std::to_string(i+1)+" inserido.");});
            ui::EndCombo();
        }
        ui::TextWrapped("Troque quando o jogo solicitar. Todos os discos deste grupo compartilham os cartões de memória.");
    }
    ui::TextWrapped("Disco principal: %s",utf8(store.rom(game.id).filename()).c_str());
    ui::TextWrapped("Discos agrupados usam o progresso do título principal. Se já estavam na biblioteca, seus registros individuais voltam a aparecer ao removê-los do grupo.");
    int remove=-1;
    for(size_t i=0;i<game.discs.size();++i){ui::PushID(int(i));ui::TextWrapped("Disco %u: %s",unsigned(i+2),utf8(path(game.discs[i]).filename()).c_str());
        ui::BeginDisabled(active);if(ui::Button("Remover do grupo"))remove=int(i);ui::EndDisabled();ui::PopID();}
    if(remove>=0)guarded([&]{auto g=store.find(game.id);auto old=g->discs;g->discs.erase(g->discs.begin()+remove);try{store.save();}catch(...){g->discs=old;throw;} });
    bool playlist=store.rom(game.id).extension()==".m3u";
    ui::BeginDisabled(active||game.discs.size()>=7||playlist);
    if(ui::Button("Adicionar disco ao grupo")){auto id=game.id;fileDialog("Adicionar disco de PS1",1,[this,id](const fs::path& p){
        auto g=store.find(id);if(!g)throw Error("Jogo ausente.");
        if(p.extension()==".m3u"||identifyMedia(p,"ps1")!="ps1")throw Error("Selecione um disco de PS1; para várias faixas, escolha o CUE.");
        auto canonical=fs::weakly_canonical(p);std::vector<std::string> all=g->discs;all.push_back(utf8(store.rom(id)));
        for(auto& old:all){std::error_code e;if(fs::equivalent(canonical,path(old),e))throw Error("Esse disco já está no grupo.");}
        for(auto& parent:store.games){
            for(auto& member:parent.discs){std::error_code e;if(fs::equivalent(canonical,path(member),e))throw Error("Esse disco já pertence a outro grupo.");}
            if(!parent.discs.empty()&&parent.id!=id){std::error_code e;if(fs::equivalent(canonical,store.rom(parent.id),e))throw Error("Este arquivo é o principal de outro grupo.");}
        }
        auto old=g->discs;g->discs.push_back(utf8(canonical));try{store.save();}catch(...){g->discs=old;throw;}notify("Disco acrescentado ao grupo.");
    });}
    ui::EndDisabled();if(active)ui::TextWrapped("Feche o jogo antes de editar o grupo. A troca de disco fica disponível durante a partida.");
    if(playlist)ui::TextWrapped("Este título já usa uma lista M3U. Seus discos são disponibilizados pelo núcleo ao abrir o jogo.");
}
void App::beginBackup(const fs::path& file,bool restore){
    if(backupJob.valid())throw Error("Já existe uma operação de backup em andamento.");
    stop();store.save();backupProgress.done=0;backupProgress.total=0;auto root=store.root;
    backupJob=std::async(std::launch::async,[this,root,file,restore]{return restore?restoreBackup(root,file,backupProgress):exportBackup(root,file,backupProgress);});
}
void App::pollBackup(){
    if(!backupJob.valid()||backupJob.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return;
    guarded([&]{auto result=backupJob.get();if(result.restored){
        Store refreshed(store.root);store=std::move(refreshed);discoverParts(store,store.systemDir);experience=readExperience(store.root);graphicsDirty=false;graphicsGameId.clear();
        for(auto& pair:thumbnails)SDL_DestroyTexture(pair.second);thumbnails.clear();galleryDirty=true;
        vsyncApplied=experience.vsync&&SDL_RenderSetVSync(renderer,1)==0;
        if(!experience.vsync)SDL_RenderSetVSync(renderer,0);
    }page=16;notify(result.message);});
}
void App::backupScreen(){
    ui::SetNextWindowPos({0,0});ui::SetNextWindowSize(ui::GetIO().DisplaySize);
    ui::Begin("Backup em andamento",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings);
    ui::Dummy({0,40});ui::TextUnformatted("Preparando seus dados");ui::TextWrapped("Aguarde a conclusão da operação. O jogo foi fechado e os arquivos estão sendo processados.");
    auto total=backupProgress.total.load(),done=backupProgress.done.load();ui::ProgressBar(total?std::min(1.f,float(done)/total):0,{std::max(100.f,ui::GetContentRegionAvail().x-40),24});ui::Text("%u de %u arquivos",done,total);ui::End();
}
void App::experiencePanel(){
    if(experienceTab<0||experienceTab>4)experienceTab=0;
    const char* sections[]={"Interface","Fluidez","Telas e discos","Efeitos","Backup"};
    for(int i=0;i<5;++i){
        if(i)ui::SameLine();bool selected=experienceTab==i;if(selected)ui::PushStyleColor(ImGuiCol_Button,ImVec4(.25f,.27f,.45f,1));
        if(ui::Button(sections[i]))experienceTab=i;
        if(selected)ui::PopStyleColor();
    }
    ui::Separator();
    if(experienceTab==0){
        bool tv=experience.tvMode;if(ui::Checkbox("Modo TV · cartões e textos maiores",&tv))guarded([&]{experience.tvMode=tv;saveExperience();if(tv&&!fullscreen)toggleFullscreen();});
        ui::TextWrapped("Use o direcional ou analógico para navegar, A para selecionar e B para voltar. No teclado, use Tab, setas, Enter e Escape.");
        bool vsync=experience.vsync;if(ui::Checkbox("VSync",&vsync))guarded([&]{setVsync(vsync);});
        ui::Text("VSync aplicado: %s",vsyncApplied?"sim":"não");
        SDL_RendererInfo info{};SDL_GetRendererInfo(renderer,&info);ui::Text("Apresentação: %s · %s",info.name?info.name:"desconhecida",info.flags&SDL_RENDERER_ACCELERATED?"acelerada pela GPU":"software");
        if(ui::Button(fullscreen?"Sair da tela cheia":"Entrar em tela cheia"))toggleFullscreen();
        if(ui::Button("Configurações gerais"))page=4;ui::SameLine();if(ui::Button("Controles e atalhos"))page=3;
        if(ui::Button("Sistemas e BIOS"))page=12;ui::SameLine();if(ui::Button("Biblioteca"))page=0;
        if(ui::Button("Encerrar aplicativo"))ask("Encerrar o Box Emulator?",[this]{quit=true;});
    }
    if(experienceTab==1){
        ui::Text("Emulação: %.1f FPS · velocidade %.0f%%",emulatedFps,core.fps>0?100*emulatedFps/core.fps:0);
        ui::Text("Interface: %.1f FPS · imagem apresentada: %.1f FPS",uiFps,imageFps);
        ui::Text("Desenho da interface e apresentação: %.2f ms",uiRenderMs);
        ui::Text("Última leitura do vídeo OpenGL: %.2f ms",core.videoReadbackMs);
        ui::TextWrapped("Imagem conta os quadros novos enviados à tela. Jogos de 25/30 FPS podem repetir imagens mesmo com o núcleo a 50/60 FPS.");
        float budget=core.loaded()?float(1000/core.fps):16.67f;
        ui::Text("Orçamento do quadro: %.2f ms",budget);
        int slow=0;for(int i=0;i<frameHistory.coreCount;++i)if(frameHistory.core[i]>budget)slow++;
        ui::Text("Amostras do núcleo acima do orçamento: %d de %d",slow,frameHistory.coreCount);
        ui::PlotLines("Tempo no núcleo (ms)",frameHistory.core.data(),frameHistory.coreCount,frameHistory.coreCount==240?frameHistory.coreCursor:0,nullptr,0,std::max(40.f,budget*2),{std::max(100.f,ui::GetContentRegionAvail().x-180),70});
        ui::PlotLines("Apresentação (ms)",frameHistory.presentation.data(),frameHistory.presentationCount,frameHistory.presentationCount==240?frameHistory.presentationCursor:0,nullptr,0,50,{std::max(100.f,ui::GetContentRegionAvail().x-180),70});
        ui::TextWrapped("Os gráficos guardam as últimas amostras da partida. A abertura deste painel pausa a medição.");
        if(core.loaded()){
            if(modern(core.systemId)){
                bool efficient=store.settings.efficientPresentation;
                if(ui::Checkbox("Apresentação leve",&efficient)){store.settings.efficientPresentation=efficient;graphicsDirty=false;guarded([&]{store.save();});}
                ui::TextWrapped("Ativado por padrão: troca Contornos 4x por bilinear para reduzir o custo de apresentação. Mantém a resolução interna e o renderizador do núcleo.");
            }
            bool overlay=store.settings.showPerformance;if(ui::Checkbox("Mostrar FPS durante o jogo",&overlay)){store.settings.showPerformance=overlay;guarded([&]{store.save();});}
            if(graphicsSupported(core.systemId)){
                if(ui::Button(quality.active?"Reiniciar medição de 30 segundos":"Medir qualidade durante 30 segundos")){quality.start(core.gameId,core.fps);paused=false;page=1;notify("Medição iniciada. Jogue normalmente durante 30 segundos.");}
                if(quality.active){ui::Text("Medição: %.1f de 30 segundos",quality.seconds);if(ui::Button("Cancelar medição"))quality=QualityMeasurement{};}
                if(quality.ready&&quality.gameId==core.gameId){
                    ui::Text("Trecho medido: %.1f s · velocidade %.1f%% · P95 do núcleo %.2f ms",quality.seconds,100*quality.speed(),quality.percentile95());
                    int suggestion=quality.recommendation(store.settings.graphics.enabled?store.settings.graphics.resolution:1);
                    ui::TextWrapped("Sugestão: %s",suggestion==0?"Original, para reduzir a carga gráfica.":suggestion==1?"Experimentar Equilibrado (2x), com margem observada neste trecho.":"Manter a configuração atual.");
                    ui::TextWrapped("A medição representa somente o trecho jogado. Em resolução nativa, uma queda de velocidade também pode exigir ajustes no núcleo ou no computador.");
                    if(suggestion>=0&&ui::Button("Salvar perfil sugerido para a próxima abertura"))guarded([&]{auto draft=store.settings;draft.graphics=graphicsPreset(core.systemId,suggestion);draft.filter=suggestion?1:0;store.saveGameGraphics(core.gameId,draft);graphicsDirty=false;notify("Perfil sugerido salvo. Reabra o jogo para aplicar a renderização.");});
                }
            }
        }else ui::TextWrapped("Abra um jogo para observar a fluidez e iniciar uma medição.");
    }
    if(experienceTab==2){
        if(core.loaded()){auto game=store.find(core.gameId);if(game){screenLayouts(*game);if(game->system=="ps1")discGroup(*game);if(!core.dualScreen()&&game->system!="ps1")ui::TextWrapped("Este console usa uma tela e não possui grupos de discos neste painel.");}}
        else ui::TextWrapped("Abra um jogo ou use os detalhes de um título para configurar telas e grupos de discos.");
    }
    if(experienceTab==3){
        if(core.loaded()){
            const char* names[]={"Desativado","LCD","CRT"};bool changed=ui::Combo("Efeito",&store.settings.screenEffect,names,3);
            if(store.settings.screenEffect)changed=ui::SliderInt("Intensidade",&store.settings.effectStrength,0,100,"%d%%")||changed;
            if(changed)guarded([&]{store.save();});
            ui::TextWrapped("LCD acrescenta uma grade de pixels. CRT combina linhas e escurecimento das bordas. A composição utiliza o renderizador de apresentação, com aceleração quando disponível.");
        }
        else ui::TextWrapped("Abra um jogo para ajustar seus efeitos de apresentação.");
    }
    if(experienceTab==4){
        ui::TextWrapped("Exporta biblioteca, controles, perfis, salvamentos, capturas e arquivos de sistema em ZIP. Jogos externos ficam como referências e podem ser reassociados nos detalhes do jogo. O login do RetroAchievements fica neste computador.");
        if(ui::Button("Exportar backup completo"))fileDialog("Exportar backup BoxEml",9,[this](const fs::path& p){beginBackup(p,false);},"BoxEml-backup.zip");
        if(ui::Button("Restaurar backup"))fileDialog("Restaurar backup BoxEml",8,[this](const fs::path& p){ask("Restaurar este backup? Os arquivos correspondentes serão substituídos. Uma cópia completa dos dados atuais será criada antes.",[this,p]{beginBackup(p,true);});});
    }
}
void App::screenEffect(ImDrawList* draw,ImVec2 pos,ImVec2 size,const Settings* draft){
    auto& settings=draft?*draft:store.settings;int effect=settings.screenEffect;
    float strength=std::clamp(settings.effectStrength,0,100)/100.f;
    if(!effect||strength<=0||size.x<=0||size.y<=0)return;
    draw->PushClipRect(pos,{pos.x+size.x,pos.y+size.y},true);
    int alpha=int((effect==1?42:70)*strength);
    float stepY=std::max(effect==1?3.f:2.f,size.y/std::max(1u,core.height));
    for(float y=pos.y;y<pos.y+size.y;y+=stepY)draw->AddLine({pos.x,y},{pos.x+size.x,y},IM_COL32(0,0,0,alpha));
    if(effect==1){float stepX=std::max(3.f,size.x/std::max(1u,core.width));for(float x=pos.x;x<pos.x+size.x;x+=stepX)draw->AddLine({x,pos.y},{x,pos.y+size.y},IM_COL32(0,0,0,alpha));}
    else{
        float edge=std::min(size.x,size.y)*.08f;auto dark=IM_COL32(0,0,0,int(105*strength)),clear=IM_COL32(0,0,0,0);
        draw->AddRectFilledMultiColor(pos,{pos.x+size.x,pos.y+edge},dark,dark,clear,clear);
        draw->AddRectFilledMultiColor({pos.x,pos.y+size.y-edge},{pos.x+size.x,pos.y+size.y},clear,clear,dark,dark);
        draw->AddRectFilledMultiColor(pos,{pos.x+edge,pos.y+size.y},dark,clear,clear,dark);
        draw->AddRectFilledMultiColor({pos.x+size.x-edge,pos.y},{pos.x+size.x,pos.y+size.y},clear,dark,dark,clear);
    }
    draw->PopClipRect();
}
}
namespace ad {
void App::prepareNavigation(){
    auto& io=ImGui::GetIO();bool enabled=!core.loaded()||page!=1||paused||focusPause||dialogMode||confirmation;
    if(enabled)io.ConfigFlags|=ImGuiConfigFlags_NavEnableGamepad;
    else io.ConfigFlags&=~ImGuiConfigFlags_NavEnableGamepad;
    if(!raw||controller||!enabled)return;
    io.BackendFlags|=ImGuiBackendFlags_HasGamepad;
    SDL_JoystickUpdate();auto down=readPad();
    auto key=[&](ImGuiKey k,bool pressed){io.AddKeyEvent(k,pressed);};
    key(ImGuiKey_GamepadFaceDown,bool(down&bit(store.settings.padButtons[7])));
    key(ImGuiKey_GamepadFaceRight,bool(down&bit(store.settings.padButtons[0])));
    unsigned hat=SDL_JoystickNumHats(raw)>0?SDL_JoystickGetHat(raw,0):0;
    int x=SDL_JoystickNumAxes(raw)>0?SDL_JoystickGetAxis(raw,0):0,y=SDL_JoystickNumAxes(raw)>1?SDL_JoystickGetAxis(raw,1):0;
    key(ImGuiKey_GamepadDpadLeft,bool(hat&SDL_HAT_LEFT)||x<-19000);
    key(ImGuiKey_GamepadDpadRight,bool(hat&SDL_HAT_RIGHT)||x>19000);
    key(ImGuiKey_GamepadDpadUp,bool(hat&SDL_HAT_UP)||y<-19000);
    key(ImGuiKey_GamepadDpadDown,bool(hat&SDL_HAT_DOWN)||y>19000);
    key(ImGuiKey_GamepadL1,bool(down&bit(store.settings.padButtons[8])));
    key(ImGuiKey_GamepadR1,bool(down&bit(store.settings.padButtons[9])));
}
}
