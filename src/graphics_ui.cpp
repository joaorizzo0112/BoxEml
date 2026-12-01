#include "app.hpp"
#include "video.hpp"
#include <algorithm>
namespace ad {
namespace ui=ImGui;
void App::graphicsSettings(){
    auto game=store.find(managingId);
    if(!game||!graphicsSupported(game->system)){ui::TextWrapped("Selecione um jogo de DS, DSi, PS1, PS2 ou PSP na biblioteca.");return;}
    ui::TextWrapped("%s",game->title.c_str());
    graphicsPanel(*game);
}
void App::updateGraphicsPreview(){
    if(!core.loaded()||core.gameId!=graphicsGameId)return;
    auto filter=presentationFilter(graphicsDraft.filter,core.width,core.height,modern(core.systemId)&&graphicsDraft.efficientPresentation);
    if(graphicsPreviewTexture&&graphicsPreviewFrame==core.frame&&graphicsPreviewFilter==filter&&graphicsPreviewColors==graphicsDraft.colors&&graphicsPreviewStrength==graphicsDraft.smoothing)return;
    unsigned factor=filter==3?4:1;
    unsigned w=core.width*factor,h=core.height*factor;
    if(graphicsPreviewTexture){
        int oldW=0,oldH=0;SDL_QueryTexture(graphicsPreviewTexture,nullptr,nullptr,&oldW,&oldH);
        if(oldW!=int(w)||oldH!=int(h)){SDL_DestroyTexture(graphicsPreviewTexture);graphicsPreviewTexture=nullptr;}
    }
    if(!graphicsPreviewTexture)graphicsPreviewTexture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,w,h);
    if(!graphicsPreviewTexture)throw Error(SDL_GetError());
    auto colored=tuneColors(core.pixels,graphicsDraft.colors);
    if(filter==3)colored=smooth4(colored,core.width,core.height,graphicsDraft.smoothing);
    if(SDL_UpdateTexture(graphicsPreviewTexture,nullptr,colored.data(),w*4))throw Error(SDL_GetError());
    SDL_SetTextureScaleMode(graphicsPreviewTexture,filter==1||filter==3?SDL_ScaleModeLinear:SDL_ScaleModeNearest);
    graphicsPreviewFrame=core.frame;graphicsPreviewFilter=filter;graphicsPreviewColors=graphicsDraft.colors;graphicsPreviewStrength=graphicsDraft.smoothing;
}
void App::graphicsPanel(const Game& game){
    if(!ui::CollapsingHeader("Qualidade gráfica",ImGuiTreeNodeFlags_DefaultOpen))return;
    if(graphicsGameId!=game.id||!graphicsDirty){
        graphicsGameId=game.id;
        graphicsDraft=store.settingsForGame(game.id);
        if(!graphicsDraft.graphics.enabled){
            graphicsDraft.graphics.preset=3;
            graphicsDraft.graphics.software=game.system=="nds"||game.system=="dsi";
            if(game.system=="ps2"){
                auto previous=readJson(sessionDir(store,game)/"profile.json",json::object());
                graphicsDraft.graphics.software=previous.value("softwareVideo",false);
            }
        }
        graphicsDraft.graphics=boundedGraphics(graphicsDraft.graphics,game.system);
        graphicsDirty=false;
    }
    auto& options=graphicsDraft.graphics;
    const char* presets[]={"Original","Equilibrado","Alta qualidade","Personalizado"};
    int preset=options.preset;
    if(ui::Combo("Perfil gráfico",&preset,presets,4)){
        if(preset<3){
            options=graphicsPreset(game.system,preset);
            graphicsDraft.filter=preset==0?0:1;
            graphicsDraft.videoMode=preset==0&&(game.system=="nds"||game.system=="dsi")?1:0;
        }else{options.enabled=true;options.preset=3;}
        graphicsDirty=true;
    }
    ui::TextWrapped("Original usa a resolução nativa. Equilibrado usa 2x. Alta qualidade usa até 4x no DS/DSi e PSP, e 3x no PS2.");
    bool changed=false;
    if(game.system=="nds"||game.system=="dsi"||game.system=="ps2"||game.system=="psp"){
        int rendererMode=options.software?0:1;
        const char* renderers[]={"Software · resolução nativa","OpenGL · resolução ampliada"};
        if(ui::Combo("Renderização",&rendererMode,renderers,2)){options.software=rendererMode==0;changed=true;}
    }
    const char* resolutions[]={"1x · nativa","2x","3x","4x"};
    int resolution=options.resolution-1;
    ui::BeginDisabled(options.software);
    if(ui::Combo("Resolução interna",&resolution,resolutions,game.system=="ps1"?2:game.system=="ps2"?3:4)){
        options.resolution=resolution+1;changed=true;
    }
    ui::EndDisabled();
    if(options.software)ui::TextDisabled("A renderização por software usa 1x.");
    if(game.system=="ps1")ui::TextWrapped("A resolução aprimorada beneficia o 3D. Sprites e cenários 2D conservam a definição dos arquivos originais.");
    if(game.system=="ps2"){
        const char* anisotropic[]={"Desativado","2x","4x","8x","16x"};
        const char* textures[]={"Pixels nítidos","Bilinear do PS2","Bilinear com sprites nítidos"};
        const char* deinterlace[]={"Automático","Desativado","Mistura de campos","Adaptativo"};
        ui::BeginDisabled(options.software);
        changed=ui::Combo("Filtragem anisotrópica",&options.anisotropic,anisotropic,5)||changed;
        changed=ui::Combo("Filtragem de texturas",&options.textureFilter,textures,3)||changed;
        ui::EndDisabled();
        changed=ui::Combo("Desentrelaçamento",&options.deinterlace,deinterlace,4)||changed;
    }
    const char* filters[]={"Pixels nítidos","Bilinear suave","Linhas de tela","Contornos 4x"};
    const char* scaling[]={"Proporção original","Escala inteira","Preencher a tela"};
    changed=ui::Combo("Filtro de apresentação",&graphicsDraft.filter,filters,4)||changed;
    changed=ui::Checkbox("Apresentação leve",&graphicsDraft.efficientPresentation)||changed;
    if(graphicsDraft.efficientPresentation)ui::TextWrapped("Troca Contornos 4x por bilinear para reduzir o custo de apresentação. Mantém a resolução interna e o renderizador do núcleo.");
    changed=ui::Combo("Escala da imagem",&graphicsDraft.videoMode,scaling,3)||changed;
    const char* effects[]={"Desativado","LCD","CRT"};
    changed=ui::Combo("Efeito de tela",&graphicsDraft.screenEffect,effects,3)||changed;
    if(graphicsDraft.screenEffect)changed=ui::SliderInt("Intensidade do efeito",&graphicsDraft.effectStrength,0,100,"%d%%")||changed;
    changed=ui::Checkbox("Mostrar FPS e velocidade de emulação",&graphicsDraft.showPerformance)||changed;
    if(changed){graphicsDirty=true;options.enabled=true;options.preset=3;}
    const bool active=core.loaded()&&core.gameId==game.id;
    if(graphicsDraft.filter==3&&!graphicsDraft.efficientPresentation)ui::TextWrapped("Contornos 4x amplia a imagem pela CPU até 640 x 512 e pode reduzir os FPS. Acima disso, usa bilinear.");
    if(active){
        ui::Text("Saída atual %u x %u · alvo %.2f FPS",core.width,core.height,core.fps);
        if(originalTexture){
            updateGraphicsPreview();
            float aspect=std::max(.1f,core.aspectRatio);
            float width=std::max(1.f,std::min({300.f,(ui::GetContentRegionAvail().x-16)/2,200.f*aspect}));
            float height=width/aspect;
            ui::BeginGroup();ui::TextUnformatted("Antes · quadro do núcleo");
            ui::Image((ImTextureID)(intptr_t)originalTexture,{width,height});ui::EndGroup();ui::SameLine();
            ui::BeginGroup();ui::TextUnformatted("Depois · filtro e efeito");
            auto pos=ui::GetCursorScreenPos();
            ui::Image((ImTextureID)(intptr_t)graphicsPreviewTexture,{width,height});
            screenEffect(ui::GetWindowDrawList(),pos,{width,height},&graphicsDraft);
            if(graphicsDraft.filter==2)for(float y=pos.y;y<pos.y+height;y+=std::max(2.f,height/core.height))
                ui::GetWindowDrawList()->AddLine({pos.x,y},{pos.x+width,y},IM_COL32(0,0,0,60));
            ui::EndGroup();
            ui::TextWrapped("A prévia compara o filtro no quadro atual. A resolução interna muda ao reabrir o jogo.");
        }
    }else ui::TextWrapped("Abra este jogo para comparar os filtros na prévia.");
    auto save=[&]{
        graphicsDraft.graphics.enabled=true;
        store.saveGameGraphics(game.id,graphicsDraft);
        graphicsDirty=false;graphicsPreviewFrame=UINT64_MAX;
        notify("Gráficos salvos para este jogo. Resolução e renderização entram na próxima abertura.");
    };
    if(ui::Button("Salvar ajustes"))guarded(save);
    ui::SameLine();
    if(ui::Button("Restaurar configuração estável"))guarded([&]{
        graphicsDraft.graphics=graphicsPreset(game.system,0);
        graphicsDraft.filter=0;
        graphicsDraft.videoMode=game.system=="nds"||game.system=="dsi"?1:0;
        graphicsDirty=true;save();
    });
    if(active){
        auto saved=store.settingsForGame(game.id).graphics;
        bool pending=graphicsCoreOptions(game.system,saved)!=core.appliedGraphics;
        if(pending)ui::TextWrapped("Há ajustes de renderização aguardando a reabertura.");
        bool canResume=core.supportsStates()&&!protectAuto&&!restoreAfterBoot;
        ui::BeginDisabled(!canResume);
        if(ui::Button("Reabrir e aplicar com estado salvo"))guarded([&]{
            save();
            auto id=game.id;
            saveSlot(0);
            auto previous=protectAuto;protectAuto=true;
            try{stop();}catch(...){protectAuto=previous;throw;}
            protectAuto=false;
            openGame(id,true);
        });
        ui::EndDisabled();
        if(!core.supportsStates())ui::TextWrapped("No modo DSi, salve pelo menu do jogo e reabra para aplicar a renderização.");
    }
}
}
