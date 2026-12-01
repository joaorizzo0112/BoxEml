#include "app.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>
#include "stb_image.h"
namespace ad {
namespace ui=ImGui;
namespace {
const ImVec4 muted{.58f,.60f,.66f,1},accent{.68f,.63f,1,1};
void caption(const std::string& s){ui::TextColored(muted,"%s",s.c_str());}
void wrap(const std::string& s){ui::TextWrapped("%s",s.c_str());}
bool action(const char* label,ImVec2 size={0,32},bool primary=false){
    if(primary){ui::PushStyleColor(ImGuiCol_Button,{.59f,.55f,.91f,1});ui::PushStyleColor(ImGuiCol_Text,{.07f,.06f,.12f,1});}
    bool hit=ui::Button(label,size);if(primary)ui::PopStyleColor(2);
    return hit;
}
std::string lower(std::string s){std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return std::tolower(c);});return s;}
void fitImage(SDL_Texture* texture,ImVec2 pos,ImVec2 size,bool crop=false){
    int w=1,h=1;SDL_QueryTexture(texture,nullptr,nullptr,&w,&h);auto d=ui::GetWindowDrawList();
    float f=crop?std::max(size.x/w,size.y/h):std::min(size.x/w,size.y/h);ImVec2 scaled{w*f,h*f};
    if(crop){ImVec2 uv{(1-size.x/scaled.x)/2,(1-size.y/scaled.y)/2};d->AddImage((ImTextureID)(intptr_t)texture,pos,{pos.x+size.x,pos.y+size.y},uv,{1-uv.x,1-uv.y});}
    else{ImVec2 p{pos.x+(size.x-scaled.x)/2,pos.y+(size.y-scaled.y)/2};d->AddImage((ImTextureID)(intptr_t)texture,p,{p.x+scaled.x,p.y+scaled.y});}
}
}
void App::invalidateImage(const fs::path& file){auto it=thumbnails.find(utf8(file));if(it!=thumbnails.end()){SDL_DestroyTexture(it->second);thumbnails.erase(it);}}
void App::continueGame(const std::string& id){
    if(core.gameId==id){page=1;paused=false;return;}
    openGame(id,true);
}
void App::manageGame(const std::string& id){managingId=id;auto g=store.find(id);if(!g)return;std::snprintf(editTitle,sizeof editTitle,"%s",g->title.c_str());page=7;}
void App::setLocalCover(const std::string& id,const fs::path& file){
    if(!store.find(id))throw Error("Jogo não encontrado.");auto data=readBytes(file,8*1024*1024);int w=0,h=0,n=0;
    if(!stbi_info_from_memory(data.data(),int(data.size()),&w,&h,&n)||w<1||h<1||w>2048||h>2048)throw Error("Selecione uma imagem PNG ou JPG de até 2048×2048 pixels e 8 MB.");
    auto pixels=stbi_load_from_memory(data.data(),int(data.size()),&w,&h,&n,4);if(!pixels)throw Error("Não foi possível ler essa imagem.");stbi_image_free(pixels);
    atomicWrite(store.cover(id),data,false);invalidateImage(store.cover(id));notify("Capa adicionada. O arquivo da ROM foi mantido.");
}
void App::library(){
    ui::PushStyleVar(ImGuiStyleVar_WindowPadding,{24,20});
    ui::BeginChild("Biblioteca de jogos",{0,0},ImGuiChildFlags_AlwaysUseWindowPadding);
    float width=ui::GetContentRegionAvail().x;
    if(auto logo=thumbnail(base/"assets/BoxEml.png")){ui::Image((ImTextureID)(intptr_t)logo,{38,38});ui::SameLine();}
    ui::PushFont(heading);ui::TextUnformatted("Biblioteca");ui::PopFont();
    caption("Seus jogos, prontos para continuar.");
    if(experience.tvMode){
        if(action("Experiência e backup",{230,42}))page=16;ui::SameLine();
        if(action("Sistemas e BIOS",{210,42}))page=12;ui::SameLine();
        if(action("Controles",{150,42}))page=3;ui::SameLine();
        if(action("Sair",{80,42}))ask("Encerrar o Box Emulator?",[&]{quit=true;});
    }ui::Dummy({0,10});
    ui::SetNextItemWidth(std::max(120.f,width-328));ui::InputTextWithHint("##busca","Buscar jogo...",search,sizeof search);ui::SameLine();
    if(action("Adicionar jogo",{160,32},true))openRomPicker();ui::SameLine();if(action("Importar pasta",{145,32}))openFolderPicker();ui::Dummy({0,9});
    const char* filters[]={"Todos","Favoritos","Recentes"};
    for(int i=0;i<3;i++){if(i)ui::SameLine();if(action(filters[i],{110,30},libFilter==i))libFilter=i;}
    
    if(width>650){ui::SameLine(width-245);if(action(achievements->connected()?"Conta e conquistas":"Conectar RetroAchievements",{245,30}))page=6;}
    ui::Dummy({0,8});ui::SetNextItemWidth(250);auto filterTitle=librarySystem.empty()?"Todos os consoles":systemInfo(librarySystem).name;
    bool consoles=ui::BeginCombo("Console",filterTitle);
    if(consoles){if(ui::Selectable("Todos os consoles",librarySystem.empty()))librarySystem.clear();for(auto& system:systems()){if(ui::Selectable(system.name,librarySystem==system.id))librarySystem=system.id;}ui::EndCombo();}
    ui::Dummy({0,12});std::vector<std::string> shown;auto q=lower(search);
    std::vector<std::string> grouped;
    auto groupKey=[&](std::string value){
#ifdef _WIN32
        return lower(value);
#else
        return value;
#endif
    };
    for(auto& parent:store.games)for(auto& member:parent.discs)grouped.push_back(groupKey(member));
    for(auto& g:store.games)if((g.source.empty()||std::find(grouped.begin(),grouped.end(),groupKey(g.source))==grouped.end())&&(librarySystem.empty()||g.system==librarySystem||(librarySystem=="dsi"&&g.system=="nds"))&&(!libFilter||(libFilter==1?g.favorite:g.lastPlayed>0))&&(q.empty()||lower(g.title).find(q)!=std::string::npos))shown.push_back(g.id);
    
    std::sort(shown.begin(),shown.end(),[&](auto& a,auto& b){auto x=store.find(a),y=store.find(b);if(libFilter==2&&x->lastPlayed!=y->lastPlayed)return x->lastPlayed>y->lastPlayed;return lower(x->title)<lower(y->title);});
    if(shown.empty()){
        ui::Dummy({0,30});wrap(store.games.empty()?"Sua biblioteca está pronta para receber jogos. Use Adicionar jogo, Importe uma pasta ou arraste uma ROM ou ZIP para esta janela.":"Nenhum jogo corresponde à busca ou ao filtro.");
        ui::Dummy({0,14});if(action("Jogar demonstração",{220,36},true))guarded([&]{playDemo();});
    }
    int columns=std::clamp(int((width+18)/(experience.tvMode?380:300)),1,5);
    std::string launch,detail;bool resume=false;
    if(!shown.empty()&&ui::BeginTable("Grade de jogos",columns,ImGuiTableFlags_SizingStretchSame)){
        for(auto& id:shown){ui::TableNextColumn();auto g=store.find(id);ui::PushID(id.c_str());
            float cw=ui::GetContentRegionAvail().x;float coverH=core.loaded()&&!experience.tvMode?145.f:std::clamp(cw*.85f,175.f,300.f);
            ui::PushStyleVar(ImGuiStyleVar_WindowPadding,{12,12});ui::PushStyleColor(ImGuiCol_ChildBg,{.10f,.105f,.125f,1});
            ui::BeginChild("Cartucho",{0,coverH+(experience.tvMode?210:164)},ImGuiChildFlags_Borders|ImGuiChildFlags_AlwaysUseWindowPadding,ImGuiWindowFlags_NoScrollbar);
            auto origin=ui::GetCursorScreenPos();float inner=ui::GetContentRegionAvail().x;auto d=ui::GetWindowDrawList();
            SDL_Texture* cover=thumbnail(store.cover(id));if(!cover)cover=thumbnail(store.remoteCover(id));
            bool saved=(fs::exists(store.state(id,0))||(modern(g->system)&&fs::exists(autoState(store,*g))));
            cardCarousel(id,inner,coverH,cover);
            ui::Dummy({inner,coverH});ui::Dummy({0,8});
            ui::PushTextWrapPos(ui::GetCursorPosX()+inner-62);ui::TextUnformatted(g->title.c_str());ui::PopTextWrapPos();
            ui::SetCursorPosY(coverH+(experience.tvMode?65:47));caption(std::string(systemInfo(g->system).label)+" · "+duration(g->seconds));
            ui::SameLine(inner-45);if(action(g->favorite?"*":"+",{30,25})){g->favorite=!g->favorite;guarded([&]{store.save();});}if(ui::IsItemHovered())ui::SetTooltip("Favorito");
            ui::SetCursorPosY(coverH+(experience.tvMode?99:76));ui::TextColored(g->raStatus==1?ImVec4(.46,.78,.61,1):muted,"%s",compatibilityLabel(*g).c_str());
            if(ui::IsItemHovered())ui::SetTooltip("%s",compatibilityExplanation(*g).c_str());
            ui::SetCursorPosY(coverH+(experience.tvMode?140:105));bool canContinue=saved||core.gameId==id;
            bool play=action(canContinue?"Continuar":"Jogar",{std::max(80.f,inner-45),experience.tvMode?42.f:34.f},true);
            
            if(experience.tvMode&&id==shown.front())ui::SetItemDefaultFocus();
            if(play){launch=id;resume=canContinue;}
            ui::SameLine();if(action("...",{36,34}))detail=id;
            if(ui::BeginPopupContextWindow("Opções do jogo")){if(ui::MenuItem("Detalhes e capa"))detail=id;if(ui::MenuItem("Jogar desde a inicialização")){launch=id;resume=false;}ui::EndPopup();}
            ui::EndChild();ui::PopStyleColor();ui::PopStyleVar();ui::PopID();ui::Dummy({0,15});
        }
        ui::EndTable();
    }
    caption(std::to_string(shown.size())+" título(s) exibido(s) · Capas e estados ficam associados ao jogo no computador.");
    ui::EndChild();ui::PopStyleVar();
    if(!detail.empty())manageGame(detail);
    if(!launch.empty())guarded([&]{if(resume)continueGame(launch);else{if(core.gameId==launch){core.reset();resetRewind();page=1;}else openGame(launch,false);}});
}
void App::gameDetails(){
    auto g=store.find(managingId);if(!g){wrap("Jogo não encontrado.");return;}
    ui::PushFont(large);ui::TextUnformatted(g->title.c_str());ui::PopFont();ui::Dummy({0,8});
    ui::SetNextItemWidth(-1);ui::InputText("##titulo",editTitle,sizeof editTitle);
    if(action("Renomear título",{165,32},true))guarded([&]{auto title=std::string(editTitle);if(title.find_first_not_of(" \t\r\n")==std::string::npos)throw Error("Informe um título.");g->title=title;store.save();if(core.gameId==g->id)SDL_SetWindowTitle(window,(title+" | Box Emulator").c_str());notify("Título atualizado.");});
    ui::SameLine();if(action("Escolher capa",{160,32}))fileDialog("Escolher capa PNG ou JPG",4,[this,id=managingId](const fs::path& p){setLocalCover(id,p);});
    ui::SameLine();if(action("Usar capa automática",{200,32}))guarded([&]{fs::remove(store.cover(managingId));invalidateImage(store.cover(managingId));});
    ui::Dummy({0,8});auto t=thumbnail(store.cover(g->id));if(!t)t=thumbnail(store.remoteCover(g->id));if(!t)t=thumbnail(store.gameIcon(g->id));
    if(t){auto p=ui::GetCursorScreenPos();fitImage(t,p,{160,150});ui::Dummy({160,150});}
    ui::Separator();wrap(compatibilityLabel(*g));wrap(compatibilityExplanation(*g));
    ui::BeginDisabled(!achievements->connected());if(action("Verificar ROM e capa",{230,32}))guarded([&]{achievements->scan(managingId);notify("Consulta iniciada.");});ui::EndDisabled();
    if(g->raId){ui::SameLine();if(action("Página do jogo",{160,32}))SDL_OpenURL(("https://retroachievements.org/game/"+std::to_string(g->raId)).c_str());}
    ui::Dummy({0,10});ui::Separator();
    guarded([&]{auto file=store.rom(g->id);auto size=fs::file_size(file);ui::Text("Console: %s · Tamanho: %.2f MiB",systemInfo(g->system).name,double(size)/(1024*1024));
        if(g->system=="gba"&&size>0xBC){auto bytes=readBytes(file);ui::Text("Código: %s · Revisão: %u",g->code.c_str(),unsigned(bytes[0xBC]));std::string title;for(size_t i=0xA0;i<0xAC&&bytes[i];i++)if(bytes[i]>=32&&bytes[i]<127)title+=char(bytes[i]);ui::Text("Título interno: %s",title.c_str());}
        ui::Text("Núcleo: %s",systemInfo(g->system).core);});
    if(!g->source.empty()){
        wrap("Arquivo: "+g->source);
        ui::BeginDisabled(core.loaded()&&core.gameId==g->id);
        if(action("Reassociar arquivo do jogo",{245,32})){auto id=g->id;fileDialog("Localizar arquivo do jogo",1,[this,id](const fs::path& p){
            auto game=store.find(id);if(!game)throw Error("Jogo ausente.");if(identifyMedia(p,game->system)!=game->system)throw Error("Selecione um arquivo do mesmo console.");
            auto old=game->source;game->source=utf8(fs::weakly_canonical(p));try{store.save();}catch(...){game->source=old;throw;}notify("Arquivo reassociado. Saves e perfis continuam ligados ao jogo.");
        });}ui::EndDisabled();
    }else wrap("SHA-256: "+(g->contentHash.empty()?g->id:g->contentHash));if(!g->raHash.empty())wrap("Hash RetroAchievements: "+g->raHash);
    if(g->system=="ps1"||g->system=="ps2"||g->system=="psp"||g->system=="wii"){
        if(action("Corrigir console do disco",{225,30})){discSource=store.rom(g->id);discGame=g->id;discWii=true;discPlay=false;}
    }
    if(g->system=="ps1"){
        auto file=sessionDir(store,*g)/"profile.json";
        auto prefs=readJson(file,json::object());
        int mode=prefs.value("ps1Dynarec",false)?1:0;
        const char* labels[]={"Compatível (interpretador)","Recompilador"};
        if(ui::Combo("CPU do PlayStation",&mode,labels,2))guarded([&]{
            prefs["ps1Dynarec"]=mode==1;writeJson(file,prefs);
            notify("Modo de CPU salvo para a próxima abertura.");
        });
        caption("O interpretador prioriza compatibilidade. O recompilador pode oferecer mais desempenho.");
    }
    if(g->system=="wii"){auto file=sessionDir(store,*g)/"profile.json";auto opts=readJson(file,json::object());int mode=wiiProfile(store,*g);const char* labels[]={"Wii Remote + Nunchuk","Controle clássico","Wii Remote horizontal"};if(ui::Combo("Controle do Wii",&mode,labels,3)){opts["wii"]=mode;writeJson(file,opts);}}
    if((g->system=="3ds"||g->system=="n3ds")&&core.gameId!=g->id){bool n=g->system=="n3ds";if(ui::Checkbox("Usar modelo New Nintendo 3DS",&n)){g->system=n?"n3ds":"3ds";store.save();}}
    if(graphicsSupported(g->system))graphicsPanel(*g);
    screenLayouts(*g);if(g->system=="ps1")discGroup(*g);
    if(modern(g->system))caption("O motor guarda os saves na pasta individual deste jogo.");else caption(store.hasProfile(g->id)?"Perfil próprio: filtro, imagem, volume e controles.":"O perfil será salvo ao jogar e ajustar as configurações.");
    ui::Dummy({0,12});if(action("Continuar / abrir jogo",{230,34},true))guarded([&]{continueGame(managingId);});
    if(core.gameId!=managingId){ui::SameLine();if(action("Remover da biblioteca",{230,34}))ask("Remover este jogo da biblioteca? Saves, histórico e capas serão mantidos.",[this,id=managingId]{
        bool owned=store.find(id)->source.empty();auto romFile=store.rom(id);store.games.erase(std::remove_if(store.games.begin(),store.games.end(),[&](auto& game){return game.id==id;}),store.games.end());if(owned)fs::remove(romFile);store.save();page=1;notify("Jogo removido. Os salvamentos foram mantidos.");});}
}
void App::historyPanel(){
    ui::Separator();ui::TextColored(accent,"HISTÓRICO DE SALVAMENTOS");
    wrap("Até 20 versões anteriores por jogo. Antes de substituir um save ou estado, uma cópia datada é mantida. Recuperar também preserva o momento atual.");
    auto id=core.gameId;auto entries=store.history(id);if(entries.empty())caption("As cópias aparecem aqui quando um salvamento existente é substituído.");
    for(auto& entry:entries){auto key=utf8(entry.file.filename());ui::PushID(key.c_str());
        ui::Text("%s · %s",entry.date.c_str(),entry.label.c_str());ui::SameLine();
        if(action("Recuperar",{110,29}))ask("Recuperar esta versão anterior? O progresso atual será guardado no histórico.",[this,entry,id]{
            if(core.gameId!=id)throw Error("Abra o jogo correspondente.");
            if(entry.state){
                // Copy first: creating a new backup may prune the selected oldest history entry.
                auto temp=store.root/"recovery"/(id+".state");atomicWrite(temp,readBytes(entry.file,257u*1024u*1024u),false);
                auto src=entry.file;src.replace_extension(".rap");auto dst=temp;dst.replace_extension(".rap");
                if(fs::exists(src))atomicWrite(dst,readBytes(src,8*1024*1024),false);else fs::remove(dst);
                saveSlot(0);core.loadStateFile(temp);fs::remove(temp);fs::remove(dst);resetRewind();if(audio)SDL_ClearQueuedAudio(audio);core.run(0,false);
            }
            else{core.importSave(entry.file);resetRewind();achievements->reset();}
            notify("Salvamento anterior recuperado.");page=1;
        });ui::PopID();
    }
}
void App::accountPanel(){
    ui::PushFont(large);ui::TextUnformatted("RetroAchievements");ui::PopFont();wrap(achievements->accountMessage);
    ui::Dummy({0,9});
    if(!achievements->connected()){
        ui::SetNextItemWidth(350);ui::InputText("Usuário",raUser,sizeof raUser);ui::SetNextItemWidth(350);ui::InputText("Senha",raPassword,sizeof raPassword,ImGuiInputTextFlags_Password);
#ifdef _WIN32
        ui::Checkbox("Lembrar sessão neste Windows",&raRemember);
#else
        caption("Sessão somente em memória nesta compilação de testes Linux.");
#endif
        ui::BeginDisabled(achievements->loggingIn);
        if(action(achievements->loggingIn?"Conectando...":"Entrar",{160,35},true))guarded([&]{achievements->login(raUser,raPassword,raRemember);std::fill(std::begin(raPassword),std::end(raPassword),0);});ui::EndDisabled();
        ui::SameLine();if(action("Criar conta",{145,35}))SDL_OpenURL("https://retroachievements.org/createaccount.php");
        wrap("Sua senha é enviada por HTTPS e não é salva. Ao lembrar a sessão, o token é protegido pela sua conta do Windows.");return;
    }
    if(action("Desconectar",{160,33}))guarded([&]{achievements->logout();std::fill(std::begin(raWebKey),std::end(raWebKey),0);});ui::SameLine();
    if(action(achievements->scanning()?"Verificando biblioteca...":"Verificar biblioteca",{250,33}))guarded([&]{achievements->scanLibrary();});
    ui::Dummy({0,10});ui::Separator();ui::TextColored(accent,"CAPAS AUTOMÁTICAS");
    wrap("O login fornece o ícone do jogo. Para buscar a capa (ImageBoxArt), informe a chave Web API da sua conta; ela é diferente do token de login.");
    ui::SetNextItemWidth(360);ui::InputText("Chave Web API",raWebKey,sizeof raWebKey,ImGuiInputTextFlags_Password);
    if(action("Aplicar chave e buscar capas",{270,33},true))guarded([&]{achievements->setWebKey(raWebKey);std::fill(std::begin(raWebKey),std::end(raWebKey),0);notify("Chave aplicada. Busca de capas iniciada.");});
    ui::SameLine();if(action("Abrir minha conta",{170,33}))SDL_OpenURL("https://retroachievements.org/settings");
    caption(achievements->hasWebKey()?"Chave configurada. Capas baixadas ficam disponíveis sem internet.":"Sem chave: ícone automático, capa local ou imagem do último estado.");
    ui::Dummy({0,12});ui::Separator();ui::TextColored(accent,"CONQUISTAS DURANTE O JOGO");
    wrap("Esta versão usa modo casual (Softcore). Hardcore não está habilitado. Cheats desativam as conquistas da sessão; desative-os e reabra o jogo para voltar a participar.");
    if(core.loaded()){
        wrap(achievements->runtimeMessage);auto rows=achievements->list();
        for(auto& row:rows){ui::Separator();ui::TextWrapped("%s · %u pontos · %s",row.title.c_str(),row.points,row.unsupported?"Memória não suportada":row.unlocked?"Desbloqueada":"Bloqueada");caption(row.description);if(!row.progress.empty())caption(row.progress);}
    }else caption("Abra uma ROM reconhecida para ver o conjunto de conquistas.");
}
void App::gamepadWizard(){
    if(!controller){if(padWizard>=0){padWizard=-1;remapPad=-1;}caption("Conecte um controle para iniciar o assistente.");return;}
    caption(std::string("Controle: ")+SDL_GameControllerName(controller));
    if(padWizard<0){if(action("Assistente de configuração",{280,36},true)){padWizard=0;wizardButtons=store.settings.padButtons;remap=remapPad=-1;keyDown.fill(false);}}
    else{
        ui::Text("Passo %d de %d · Pressione %s no controle",padWizard+1,controlCount(),controlLabel(padWizard));
        wrap("Use botões ou o direcional digital. O analógico esquerdo já funciona para movimentar. Escape cancela sem alterar o mapa.");
        if(action("Cancelar assistente",{230,33})){padWizard=-1;notify("Assistente cancelado. Mapeamento anterior mantido.");}
    }
}
void App::performanceOverlay(){
    if(!store.settings.showPerformance||!core.loaded())return;
    auto& io=ui::GetIO();ui::SetNextWindowPos({12,fullscreen?12.f:40.f});ui::SetNextWindowBgAlpha(.85f);
    ui::Begin("Desempenho",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoFocusOnAppearing);
    if(paused||focusPause||page!=1)ui::TextUnformatted("Emulação pausada");else ui::Text("%s %.1f FPS · %.0f%%",systemInfo(core.systemId).label,emulatedFps,core.fps>0?100*emulatedFps/core.fps:0);
    ui::Text("Interface %.1f FPS · imagem %.1f FPS",uiFps,imageFps);ui::End();(void)io;
}
}
