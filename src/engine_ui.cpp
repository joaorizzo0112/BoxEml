#include "app.hpp"
#include "firmware.hpp"
#include "session_guard.hpp"
namespace ad {
namespace ui=ImGui;
void App::enginePanel(){
    if(auto g=store.find(pending)){ui::TextWrapped("%s · %s",g->title.c_str(),systemInfo(g->system).name);}
    if(ui::Button("Reconhecer pasta de BIOS"))fileDialog("Escolha a pasta com suas BIOS, firmware e NAND",5,[this](const fs::path& dir){
        if(core.loaded())throw Error("Feche o jogo antes de importar arquivos de sistema.");
        unsigned count=discoverParts(store,dir);
        notify(std::to_string(count)+" arquivo(s) adicionado(s). Os arquivos já configurados aparecem abaixo.");
    });
    ui::SameLine();if(ui::Button("Atualizar identificação"))guarded([&]{
        if(!core.loaded())discoverParts(store,store.systemDir);
        notify("Identificação atualizada.");
    });
    ui::TextWrapped("Jogos de DS usam o modo compatível. Para jogos exclusivos de DSi, configure a ARM7i, a ARM9i, o firmware e a NAND. As BIOS de compatibilidade DS já acompanham o BoxEml.");
    ui::TextWrapped("PSP não precisa de BIOS externa. O núcleo e os arquivos de suporte já acompanham o aplicativo.");
    if(ui::BeginTable("arquivos de sistema",4,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH|ImGuiTableFlags_Resizable)){
        ui::TableSetupColumn("Console",ImGuiTableColumnFlags_WidthFixed,105);
        ui::TableSetupColumn("Arquivo");ui::TableSetupColumn("Identificação");ui::TableSetupColumn(" ",ImGuiTableColumnFlags_WidthFixed,97);
        ui::TableHeadersRow();
        for(const auto& row:partSpecs()){
            ui::PushID(static_cast<int>(row.id));ui::TableNextRow();
            auto found=configuredPart(store,row.id);
            ui::TableNextColumn();ui::TextUnformatted(row.console);ui::TableNextColumn();ui::TextUnformatted(row.name);
            ui::TableNextColumn();
            if(found.valid){
                ui::TextColored({.37f,.83f,.66f,1}, "%s",found.detail=="Integrada · FreeBIOS"?"Integrada · FreeBIOS":(row.id==Part::Lynx||row.id==Part::Fds)?"Configurada":"Identificado");
                if(ui::IsItemHovered())ui::SetTooltip("%s\n%s",utf8(found.file).c_str(),found.detail.c_str());
                if(found.detail!="Integrada · FreeBIOS")ui::TextDisabled("%s",utf8(found.file.filename()).c_str());
            }else if(!found.detail.empty()){ui::TextColored({1,.63f,.42f,1},"Inválido");if(ui::IsItemHovered())ui::SetTooltip("%s\n%s",utf8(found.file).c_str(),found.detail.c_str());}
            else ui::TextWrapped("%s",row.missing);
            ui::TableNextColumn();
            if(ui::SmallButton(found.valid?"Trocar":"Selecionar"))fileDialog(std::string("Selecionar ")+row.name,7,[this,id=row.id](const fs::path& file){
                if(core.loaded())throw Error("Feche o jogo antes de alterar arquivos de sistema.");
                auto found=inspectPart(id,file);
                if(!found.valid)throw Error(found.detail.empty()?"Arquivo indisponível.":found.detail+". Confira o tipo de arquivo selecionado.");
                auto dest=partDestination(store,id,found);
                auto apply=[this,dest,found,id]{importPart(dest,found);selectPart(store,id,dest);notify("Arquivo identificado. "+found.detail);};
                std::error_code ec;if(fs::exists(dest)&&!fs::equivalent(file,dest,ec))ask("Substituir o arquivo configurado e guardar a cópia anterior?",apply);else apply();
            });
            ui::PopID();
        }
        ui::EndTable();
    }
    if(auto g=store.find(pending)){
        auto why=needsFirmware(store,*g);if(!why.empty())ui::TextWrapped("%s",why.c_str());
        ui::BeginDisabled(!why.empty());if(ui::Button("Abrir jogo selecionado")){auto id=pending;openGame(id,resumePending);}ui::EndDisabled();
    }
    if(ui::CollapsingHeader("Núcleos instalados")){
        for(const auto& sys:systems())ui::BulletText("%s · %s · %s",sys.name,sys.core,fs::is_regular_file(bundledCore(base,sys.id))?"Instalado":"Ausente");
    }
}
void App::showRecovery(){
    recoveryText=recoveryMessage(store.root);
    auto info=readJson(store.root/"logs/interrupcao.json",json::object());recoveryId=info.value("id",std::string());
}
void App::recoveryDialog(){
    if(recoveryText.empty())return;
    if(!ui::IsPopupOpen("Jogo interrompido"))ui::OpenPopup("Jogo interrompido");
    ui::SetNextWindowSize({std::min(590.f,ui::GetIO().DisplaySize.x-36),0},ImGuiCond_Appearing);
    if(ui::BeginPopupModal("Jogo interrompido",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        ui::TextWrapped("%s",recoveryText.c_str());auto g=store.find(recoveryId);
        if(g&&(g->system=="ps2"||g->system=="wii")){
            const char* retry=g->system=="wii"?"Tentar com OpenGL":"Tentar com vídeo por software";
            if(ui::Button(retry)){
                guarded([&]{auto p=sessionDir(store,*g)/"profile.json";auto prefs=readJson(p,json::object());
                    if(g->system=="wii"){prefs.erase("softwareVideo");writeJson(p,prefs);}
                    else{
                        auto draft=store.settingsForGame(g->id);draft.graphics=graphicsPreset("ps2",0);
                        draft.graphics.software=true;draft.graphics.preset=3;
                        store.saveGameGraphics(g->id,draft);graphicsDirty=false;
                    }
                    openGame(g->id,false);recoveryText.clear();ui::CloseCurrentPopup();});
            }
        }
        if(ui::Button("Copiar diagnóstico"))SDL_SetClipboardText(recoveryText.c_str());
        ui::SameLine();if(ui::Button("Voltar à biblioteca")||ui::IsKeyPressed(ImGuiKey_Escape)){recoveryText.clear();ui::CloseCurrentPopup();}
        ui::EndPopup();
    }
}
void App::discDialog(){
    if(discSource.empty())return;
    if(!ui::IsPopupOpen("Escolher console"))ui::OpenPopup("Escolher console");
    if(ui::BeginPopupModal("Escolher console",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        ui::TextWrapped("%s",utf8(discSource.filename()).c_str());
        ui::TextUnformatted("Para qual console é este disco?");
        for(auto id:{"ps1","ps2","psp","wii"}){
            if(std::string(id)=="wii"&&!discWii)continue;
            if(ui::Button(systemInfo(id).name)){
                auto file=discSource;discSource.clear();auto existing=discGame;discGame.clear();
                ui::CloseCurrentPopup();
                guarded([&]{
                    if(!existing.empty()){auto* game=store.find(existing);if(!game)throw Error("Jogo ausente.");if(core.gameId==existing)stop();store.setGameSystem(*game,id);notify("Console do jogo atualizado.");}
                    else {auto result=store.importFile(file,id);if(discPlay)start(result.front());}
                });
            }
            ui::SameLine();
        }
        if(ui::Button("Cancelar")||ui::IsKeyPressed(ImGuiKey_Escape)){discSource.clear();discGame.clear();ui::CloseCurrentPopup();}
        ui::EndPopup();
    }
}
}
