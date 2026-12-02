#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "app.hpp"
#include "video.hpp"
#include "session_guard.hpp"
#include "version.hpp"
#include "firmware.hpp"
#include "imgui/backends/imgui_impl_sdl2.h"
#include "miniz/miniz.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>
#include <cstdlib>
#include <sstream>
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include <shobjidl.h>
#include <SDL_syswm.h>
#endif
#include "stb_image.h"

namespace ad {
namespace ui=ImGui;
static const ImVec4 accent{.50f,.52f,1.f,1.f},light{.90f,.92f,.98f,1},muted{.52f,.57f,.68f,1};
static const unsigned joyIds[]={0,2,3,4,5,6,7,8,10,11,9,1};
const char* App::controlLabel(size_t index) const {
    static const char* pspLabels[]={"Cruz","SELECT","START","Cima","Baixo","Esquerda","Direita","Círculo","L","R","Triângulo","Quadrado"};
    static const char* segaLabels[]={"B","Mode","Start","Cima","Baixo","Esquerda","Direita","C","X","Z","Y","A"};
    static const char* keyLabels[]={"B","SELECT","START","Cima","Baixo","Esquerda","Direita","A","L","R","X","Y"};
    return core.loaded()&&core.systemId=="psp"?pspLabels[index]:core.loaded() && core.systemId=="sega32x" ? segaLabels[index] : keyLabels[index];
}
static void small(const char* s){ui::PushTextWrapPos(0);ui::TextColored(muted,"%s",s);ui::PopTextWrapPos();}
static void small(const std::string& s){small(s.c_str());}
static bool button(const char* s,ImVec2 size={0,0},bool primary=false){if(primary)ui::PushStyleColor(ImGuiCol_Button,ImVec4(.36,.38,.81,1));bool v=ui::Button(s,size);if(primary)ui::PopStyleColor();
    return v;}
static void gap(float n=12){ui::Dummy({0,n});}
static std::string lower(std::string s){std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return std::tolower(c);});return s;}
static void section(const char* s){gap(7);ui::TextColored(accent,"%s",s);ui::Separator();gap(5);}
static void wrapped(const std::string& s){ui::PushTextWrapPos(0);ui::TextUnformatted(s.c_str());ui::PopTextWrapPos();}
static std::vector<uint8_t> pack(const std::vector<uint8_t>& b){mz_ulong n=mz_compressBound(b.size());std::vector<uint8_t> o(n+4);uint32_t size=b.size();for(int i=0;i<4;i++)o[i]=(size>>(i*8))&255;
    if(mz_compress2(o.data()+4,&n,b.data(),b.size(),1)!=MZ_OK)throw Error("Falha ao compactar o histórico.");o.resize(n+4);return o;}
static std::vector<uint8_t> unpack(const std::vector<uint8_t>& b){if(b.size()<5)throw Error("Histórico incompleto.");mz_ulong n=uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);
    if(n>16*1024*1024)throw Error("Histórico inválido.");std::vector<uint8_t> o(n);if(mz_uncompress(o.data(),&n,b.data()+4,b.size()-4)!=MZ_OK)throw Error("Histórico inválido.");return o;}
App::App(Store& s,Core& c,SDL_Window* w,SDL_Renderer* r,const fs::path& b):store(s),core(c),window(w),renderer(r),base(b) {
    experience=readExperience(store.root);ui::GetIO().ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard|ImGuiConfigFlags_NavEnableGamepad;
    vsyncApplied=experience.vsync&&SDL_RenderSetVSync(renderer,1)==0;
    ui::StyleColorsDark();auto& st=ui::GetStyle();
    st.WindowRounding=0;st.ChildRounding=6;st.FrameRounding=5;st.PopupRounding=8;st.GrabRounding=6;
    st.WindowPadding={18,16};st.FramePadding={10,6};st.ItemSpacing={8,8};st.ScrollbarSize=9;st.WindowBorderSize=0;st.ChildBorderSize=1;
    auto* col=st.Colors;col[ImGuiCol_WindowBg]={.075,.078,.09,1};col[ImGuiCol_ChildBg]={.095,.10,.115,1};col[ImGuiCol_PopupBg]={.11,.115,.135,1};
    col[ImGuiCol_Border]={.20,.21,.245,1};col[ImGuiCol_Text]=light;col[ImGuiCol_TextDisabled]=muted;
    col[ImGuiCol_FrameBg]={.15,.155,.18,1};col[ImGuiCol_FrameBgHovered]={.15,.17,.25,1};col[ImGuiCol_FrameBgActive]={.19,.21,.32,1};
    col[ImGuiCol_Button]={.155,.16,.19,1};col[ImGuiCol_ButtonHovered]={.24,.26,.43,1};col[ImGuiCol_ButtonActive]={.32,.34,.64,1};
    col[ImGuiCol_Header]={.19,.21,.35,1};col[ImGuiCol_HeaderHovered]={.23,.26,.42,1};col[ImGuiCol_HeaderActive]={.28,.31,.52,1};
    col[ImGuiCol_Tab]=col[ImGuiCol_Button];col[ImGuiCol_TabHovered]=col[ImGuiCol_ButtonHovered];col[ImGuiCol_TabSelected]=col[ImGuiCol_Header];
    col[ImGuiCol_TabDimmed]=col[ImGuiCol_Button];col[ImGuiCol_TabDimmedSelected]=col[ImGuiCol_Header];col[ImGuiCol_TabSelectedOverline]=col[ImGuiCol_TabDimmedSelectedOverline]=accent;
    col[ImGuiCol_CheckMark]=accent;col[ImGuiCol_SliderGrab]=accent;col[ImGuiCol_SliderGrabActive]={.7,.7,1,1};
    col[ImGuiCol_MenuBarBg]={.12,.12,.13,1};col[ImGuiCol_TitleBg]={.105,.109,.125,1};col[ImGuiCol_TitleBgActive]={.15,.15,.18,1};
    col[ImGuiCol_ModalWindowDimBg]={0,0,0,.64};
    auto& io=ui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;
    ImFontConfig cfg;cfg.OversampleH=2;cfg.OversampleV=2;
    static const ImWchar ranges[]={0x20,0xFF,0x2000,0x206F,0x2190,0x21FF,0};
    auto f=utf8(base/"assets"/"Inter.ttf");font=io.Fonts->AddFontFromFileTTF(f.c_str(),16,&cfg,ranges);
    heading=io.Fonts->AddFontFromFileTTF(f.c_str(),26,&cfg,ranges);large=io.Fonts->AddFontFromFileTTF(f.c_str(),20,&cfg,ranges);
    if(!font)font=io.Fonts->AddFontDefault();if(!heading)heading=font;if(!large)large=font;
    io.FontDefault=font;
    noticeLabelFont=io.Fonts->AddFontFromFileTTF(f.c_str(),11,&cfg,ranges);
    noticeTitleFont=io.Fonts->AddFontFromFileTTF(f.c_str(),15,&cfg,ranges);
    noticeDescriptionFont=io.Fonts->AddFontFromFileTTF(f.c_str(),12,&cfg,ranges);
    if(!noticeLabelFont)noticeLabelFont=font;if(!noticeTitleFont)noticeTitleFont=font;if(!noticeDescriptionFont)noticeDescriptionFont=font;
    refreshMotionPreference();
    dialogDir=fs::current_path();
#ifdef _WIN32
    if(auto home=_wgetenv(L"USERPROFILE"))dialogDir=fs::path(home);
#else
    if(auto home=std::getenv("HOME"))dialogDir=path(home);
#endif
    if(fs::is_directory(dialogDir/"Downloads"))dialogDir/="Downloads";
    openController();
    core.rumble=[this](unsigned port,unsigned effect,uint16_t value){
        if(port||effect>1||!joystick())return false;
        rumbleMotors[effect]=value;
        return SDL_JoystickRumble(joystick(),rumbleMotors[0],rumbleMotors[1],250)==0;
    };
    achievements=std::make_unique<Achievements>(store,core);
    achievements->unlockedNotice=[this](const AchievementNotice& notice){presentAchievement(notice);};
    achievements->notify=[this](const std::string& s,bool e){notify(s,e);};
    achievements->imageChanged=[this](const fs::path& p){invalidateImage(p);};
    core.resetAchievements=[this]{achievements->reset();};
    core.saveAchievements=[this](const fs::path& p,const std::string& hash){achievements->saveProgress(p,hash);};
    core.loadAchievements=[this](const fs::path& p,const std::string& hash){achievements->loadProgress(p,hash);};
    guarded([&]{achievements->resumeLogin();});
    if(experience.tvMode)toggleFullscreen();
}
App::~App(){if(backupJob.valid())backupJob.wait();core.rumble=nullptr;core.resetAchievements=nullptr;core.saveAchievements=core.loadAchievements=nullptr;achievements.reset();if(audio)SDL_CloseAudioDevice(audio);if(controller)SDL_GameControllerClose(controller);if(raw)SDL_JoystickClose(raw);if(frameTexture)SDL_DestroyTexture(frameTexture);if(originalTexture)SDL_DestroyTexture(originalTexture);if(graphicsPreviewTexture)SDL_DestroyTexture(graphicsPreviewTexture);if(colorPreviewTexture)SDL_DestroyTexture(colorPreviewTexture);for(auto& t:thumbnails)SDL_DestroyTexture(t.second);}
void App::guarded(const std::function<void()>& f){try{f();}catch(const std::exception& e){notify(e.what(),true);}}
void App::notify(const std::string& s,bool error){notice=s;noticeError=error;noticeTime=s.empty()?0:error?12:s.rfind("Conquista desbloqueada:",0)==0?8:4.5;}
void App::ask(const std::string& t,std::function<void()> a){confirmLabel=t;confirmation=std::move(a);}
void App::resetRewind(){rewind.clear();rewindBytes=0;wasRewinding=false;}
void App::openAudio(){if(audio)SDL_CloseAudioDevice(audio);SDL_AudioSpec want{};audioRate=int(std::round(core.sampleRate));want.freq=audioRate;want.format=AUDIO_S16SYS;want.channels=2;want.samples=1024;
    audio=SDL_OpenAudioDevice(nullptr,0,&want,nullptr,0);if(audio)SDL_PauseAudioDevice(audio,0);else notify("Saída de áudio indisponível. O jogo pode continuar sem som.",true);}
void App::start(const std::string& id){
    openGame(id,store.settings.autoResume);
}
void App::openGame(const std::string& id,bool resume) {
    if(!store.find(id))throw Error("Jogo ausente.");
    if(core.gameId==id&&core.systemId==store.find(id)->system){page=1;return;}
    launchId=id;launchResume=resume;launchStep=0;launchPainted=false;
    pending.clear();page=1;
}
void App::cancelLaunch(){
    if(!launchId.empty()&&core.gameId==launchId){protectAuto=true;guarded([&]{stop();});}
    launchId.clear();launchPainted=false;page=1;accumulator=0;
}
void App::advanceLaunch(){
    if(!launchPainted)return;
    launchPainted=false;
    auto* g=store.find(launchId);
    if(!g){cancelLaunch();return;}
    try{
        if(launchStep==0){
            auto file=store.rom(g->id);if(!fs::is_regular_file(file))throw Error("Arquivo do jogo ausente: "+utf8(file));
            if(modern(g->system)){
                auto detected=identifyMedia(file,g->system);
                if(detected!=g->system){
                    store.setGameSystem(*g,detected);
                }
                auto why=needsFirmware(store,*g);
                if(!why.empty()||!fs::is_regular_file(bundledCore(base,g->system))){
                    pending=g->id;resumePending=launchResume;launchId.clear();page=12;
                    notify(why.empty()?"Núcleo ausente. Extraia a pasta cores do ZIP do aplicativo.":why,true);return;
                }
            }
        }else if(launchStep==1){
            stop();markCore(store,*g,"preparação");
            if(g->system=="wii")dolphinData(base,store.systemDir);
            if(useDsiMode(store,*g))prepareDsCompatibility(base,store);
        }else if(launchStep==2){
            markCore(store,*g,"inicialização do núcleo");store.beginProfile(g->id);
            try{
                try { core.load(g->id); }
                catch(const GraphicsError& e){
                    if(g->system!="ps2")throw;
                    logCore(e.what());logCore("Tentando renderização por software.");core.load(g->id,true);
                    notify("O jogo está usando renderização por software.");
                }
                core.solar(store.settings.solar);
            }catch(...){store.endProfile();throw;}
            protectAuto=true;restoreAfterBoot=false;
        }else if(launchStep==3){
            if(store.settings.windowImageWidth){int mode=store.settings.videoMode;setGameSize(store.settings.windowImageWidth);store.settings.videoMode=mode;}
            cheatList=store.cheats(g->id);paused=false;focusPause=false;fastForward=false;accumulator=0;session=0;resetRewind();
            SDL_SetWindowTitle(window,(g->title+" | Box Emulator").c_str());
            openAudio();achievements->start(g->id);previewFrame=UINT64_MAX;performanceClock=0;performanceFrames=0;emulatedFps=0;frameHistory.clear();quality=QualityMeasurement{};
            presentationStamp=0;presentationFrames=presentedImages=0;presentationClock=presentationCost=0;uiFps=imageFps=uiRenderMs=0;imageUploaded=false;
            protectAuto=false;restoreAfterBoot=launchResume&&core.supportsStates()&&(fs::exists(store.state(g->id,0))||core.hasLegacySlot(0));
        }else{
            if(core.frame==0)markCore(store,*g,"primeiros quadros");
            if(restoreAfterBoot&&!modern(core.systemId))restoreAuto();
            for(int i=0;i<3;++i){core.run(0,false);achievements->frame();}
            if(!core.readyForStates())return;
            if(restoreAfterBoot&&core.videoFrames)restoreAuto();
            g->lastPlayed=std::time(nullptr);store.beginSession(g->id);store.save();
            markCore(store,*g,"emulação");launchId.clear();page=1;return;
        }
        ++launchStep;
    }catch(const std::exception& e){
        if(!core.loaded()||core.gameId==launchId){cancelLaunch();clearCore(store);}else{launchId.clear();page=1;}
        notify(e.what(),true);
    }
}
void App::restoreAuto(){
    restoreAfterBoot=false;
    try{core.loadState(0);notify("Sessão anterior restaurada.");}
    catch(const std::exception& e){protectAuto=true;notify(std::string("Estado automático anterior preservado. ")+e.what(),true);}
}
void App::stop(){if(!core.loaded())return;
    if(auto* game=store.find(core.gameId))markCore(store,*game,"salvamento ao fechar");
    if(core.supportsStates()&&core.readyForStates()&&!protectAuto&&!restoreAfterBoot&&(!modern(core.systemId)||core.frame>0))guarded([&]{saveSlot(0);});
    restoreAfterBoot=false;core.flushSave();store.endSession();store.save();achievements->stop();
    if(auto* game=store.find(core.gameId))markCore(store,*game,"encerramento do núcleo");
    core.unload();clearCore(store);store.endProfile();if(audio)SDL_ClearQueuedAudio(audio);resetRewind();SDL_SetWindowTitle(window,"Box Emulator");}
void App::shutdown(){if(backupJob.valid()){backupJob.wait();pollBackup();}stop();store.save();}
void App::importInitial(const fs::path& p,const std::string& hint){
    try{auto ids=store.importFile(p,hint);start(ids.front());}
    catch(const DiscChoice& choice){discSource=p;discWii=choice.allowWii;discGame.clear();discPlay=true;}
}
void App::import(const fs::path& p){importInitial(p,librarySystem);}
void App::saveSlot(int slot){core.saveState(slot);auto p=utf8(store.thumbnail(core.gameId,slot));auto it=thumbnails.find(p);if(it!=thumbnails.end()){SDL_DestroyTexture(it->second);thumbnails.erase(it);}notify(slot?"Estado salvo no slot "+std::to_string(slot)+".":"Estado automático salvo.");}
void App::loadSlot(int slot){core.loadState(slot);resetRewind();if(audio)SDL_ClearQueuedAudio(audio);core.run(0,false);notify("Estado carregado.");}
void App::screenshot(){if(!core.loaded())return;auto p=store.shotsDir/(core.gameId+"-"+timestamp()+"-"+std::to_string(++screenshotCounter)+".png");
    if(!writePng(p,core.width,core.height,core.pixels))throw Error("Não foi possível salvar a captura.");store.registerShot(p,core.gameId);galleryDirty=true;notify("Captura salva. Abra Ferramentas > Galeria de capturas.");}
void App::openData(){std::string uri="file://";
#ifdef _WIN32
    uri+='/';
#endif
    const char* hex="0123456789ABCDEF";for(unsigned char c:store.root.generic_u8string()){
        if(std::isalnum(c)||c=='/'||c==':'||c=='-'||c=='_'||c=='.'||c=='~')uri+=c;else{uri+='%';uri+=hex[c>>4];uri+=hex[c&15];}}
    if(SDL_OpenURL(uri.c_str())!=0)notify("Pasta de dados: "+utf8(store.root));}
void App::event(const SDL_Event& e){
    if(backupJob.valid()){if(e.type==SDL_DROPFILE)SDL_free(e.drop.file);return;}
    if(!launchId.empty()){
        if(e.type==SDL_KEYDOWN && e.key.keysym.scancode==SDL_SCANCODE_ESCAPE){cancelLaunch();return;}
        if(e.type==SDL_DROPFILE){SDL_free(e.drop.file);return;}
        if(e.type!=SDL_CONTROLLERDEVICEADDED&&e.type!=SDL_CONTROLLERDEVICEREMOVED&&e.type!=SDL_JOYDEVICEADDED&&e.type!=SDL_JOYDEVICEREMOVED)return;
    }
    if(e.type==SDL_DROPFILE){std::string f=e.drop.file;SDL_free(e.drop.file);guarded([&]{if(fs::is_directory(path(f)))importFolder(path(f));else import(path(f));});}
    if(e.type==SDL_CONTROLLERDEVICEADDED||e.type==SDL_CONTROLLERDEVICEREMOVED||e.type==SDL_JOYDEVICEADDED||e.type==SDL_JOYDEVICEREMOVED)openController();
    padEvent(e);
    if(((e.type==SDL_CONTROLLERBUTTONDOWN&&e.cbutton.button==SDL_CONTROLLER_BUTTON_B)||(e.type==SDL_JOYBUTTONDOWN&&raw&&e.jbutton.button==store.settings.padButtons[0]))&&captureAction<0&&padWizard<0&&remapPad<0){
        if(dialogMode||confirmation){padState.clear(readPad());cancelPopup=true;return;}
        if(page!=1){padState.clear(readPad());if(experience.tvMode&&page==0)page=1;else closePanel=true;return;}
    }
    if(e.type==SDL_WINDOWEVENT&&e.window.windowID!=0&&e.window.windowID!=SDL_GetWindowID(window))return;
    if(e.type==SDL_WINDOWEVENT){if(e.window.event==SDL_WINDOWEVENT_FOCUS_LOST){focus=false;keyDown.fill(false);core.pointerPressed=false;padState.clear(readPad());captureAction=-1;if(store.settings.pauseUnfocused)focusPause=true;}
        if(e.window.event==SDL_WINDOWEVENT_FOCUS_GAINED){focus=true;focusPause=false;}}
    if(e.type==SDL_CONTROLLERBUTTONDOWN && padWizard>=0){
        if(!controller||e.cbutton.which!=SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller)))return;
        auto begin=wizardButtons.begin();if(std::find(begin,begin+padWizard,int(e.cbutton.button))!=begin+padWizard){notify("Esse botão já foi usado neste assistente. Escolha outro.",true);return;}
        wizardButtons[padWizard++]=e.cbutton.button;
        if(padWizard==controlCount()){for(size_t i=padWizard;i<wizardButtons.size();i++)if(std::find(wizardButtons.begin(),wizardButtons.begin()+i,wizardButtons[i])!=wizardButtons.begin()+i)for(int value=0;value<21;value++)if(std::find(wizardButtons.begin(),wizardButtons.begin()+i,value)==wizardButtons.begin()+i){wizardButtons[i]=value;break;}store.settings.padButtons=wizardButtons;padWizard=-1;guarded([&]{store.save();});notify("Controle configurado. O mapeamento foi salvo neste perfil.");}return;
    }
    if(e.type==SDL_CONTROLLERBUTTONDOWN && remapPad>=0 && joystick() && e.cbutton.which==SDL_JoystickInstanceID(joystick())){int next=e.cbutton.button;int i=remapPad;auto& keys=store.settings.padButtons;
        auto it=std::find(keys.begin(),keys.end(),next);if(it!=keys.end())*it=keys[i];keys[i]=next;remapPad=-1;guarded([&]{store.save();});notify("Botão do gamepad atualizado.");return;}
    if(e.type==SDL_KEYUP && e.key.keysym.scancode<SDL_NUM_SCANCODES)keyDown[e.key.keysym.scancode]=false;
    if(e.type!=SDL_KEYDOWN || e.key.repeat)return;
    auto k=e.key.keysym.scancode;if(k<SDL_NUM_SCANCODES)keyDown[k]=true;
    if(captureAction>=0){if(k==SDL_SCANCODE_ESCAPE){captureAction=-1;captured=0;}return;}
    if(remapShortcut>=0){
        if(k==SDL_SCANCODE_ESCAPE){remapShortcut=-1;keyDown[k]=false;return;}
        if(k>=SDL_SCANCODE_LCTRL&&k<=SDL_SCANCODE_RGUI)return;
        if(e.key.keysym.mod&KMOD_GUI){notify("Escolha um atalho sem a tecla do sistema.",true);return;}
        guarded([&]{store.setHotkey(static_cast<ShortcutAction>(remapShortcut),{int(k),shortcutModifiers(e.key.keysym.mod)});remapShortcut=-1;notify("Atalho atualizado.");});keyDown[k]=false;return;
    }
    if(padWizard>=0){if(k==SDL_SCANCODE_ESCAPE){padWizard=-1;notify("Assistente cancelado.");}return;}
    if(remap>=0){if(k==SDL_SCANCODE_ESCAPE){remap=-1;return;}
        if(store.reservedGameKey(k)){notify("Tecla reservada a um atalho do aplicativo. Altere o atalho ou escolha outra tecla.",true);return;}
        auto& keys=store.settings.keys;auto it=std::find(keys.begin(),keys.end(),int(k));if(it!=keys.end())*it=keys[remap];keys[remap]=k;remap=-1;guarded([&]{store.save();});notify("Tecla atualizada.");return;}
    if(k==SDL_SCANCODE_ESCAPE&&(dialogMode||confirmation)){cancelPopup=true;return;}
    if(ui::GetIO().WantTextInput || dialogMode || confirmation)return;
    if(k==SDL_SCANCODE_ESCAPE&&!selectedShot.empty()){selectedShot.clear();return;}
    if(k==SDL_SCANCODE_ESCAPE&&experience.tvMode&&page==0){page=1;return;}
    if(k==SDL_SCANCODE_ESCAPE && page!=1){closePanel=true;return;}
    if(k==SDL_SCANCODE_ESCAPE && fullscreen){toggleFullscreen();return;}
    for(size_t i=0;i<shortcutCount;i++)if(matches(store.hotkeys[i],k,shortcutModifiers(e.key.keysym.mod))){
        auto action=static_cast<ShortcutAction>(i);if(action!=ShortcutAction::FastForward&&action!=ShortcutAction::Rewind)keyDown[k]=false;
        guarded([&]{dispatchShortcut(action);});return;
    }

}
uint16_t App::input(){uint16_t mask=0;core.analog={};
    if(!focus || ui::GetIO().WantTextInput || dialogMode || confirmation)return 0;
    bool modifiers=keyDown[SDL_SCANCODE_LCTRL]||keyDown[SDL_SCANCODE_RCTRL]||keyDown[SDL_SCANCODE_LALT]||keyDown[SDL_SCANCODE_RALT];
    for(size_t i=0;i<shortcutCount;i++)if(store.hotkeys[i].modifiers&&shortcutHeld(static_cast<ShortcutAction>(i)))modifiers=true;
    for(size_t i=0;i<size_t(controlCount());i++){bool pressed=!modifiers&&keyDown[store.settings.keys[i]];
        if(joystick())pressed|=bool((padState.down&~padState.blocked)&bit(store.settings.padButtons[i]));
        if(pressed)mask|=1u<<joyIds[i];}
    if(joystick() && modern(core.systemId)){
        auto buttons=padState.down & ~padState.blocked;
        if(controller){
            for(int n=0;n<4;n++){
                int value=SDL_GameControllerGetAxis(controller,SDL_GameControllerAxis(n));
                core.analog[n]=std::abs(value)>store.settings.deadZone?int16_t(value):0;
            }
            for(auto extra:{std::pair{21,12},std::pair{22,13},std::pair{7,14},std::pair{8,15}})
                if(buttons&bit(extra.first))mask|=1u<<extra.second;
        }else{
            for(int n=0;n<4;n++){
                int v=n<SDL_JoystickNumAxes(raw)?SDL_JoystickGetAxis(raw,n):0;
                core.analog[n]=std::abs(v)>store.settings.deadZone?int16_t(v):0;
            }
            for(unsigned n=0;n<4;n++)if(buttons&bit(32+n))mask|=1u<<(4+n);
        }
    } else if(controller){auto x=SDL_GameControllerGetAxis(controller,SDL_CONTROLLER_AXIS_LEFTX),y=SDL_GameControllerGetAxis(controller,SDL_CONTROLLER_AXIS_LEFTY);
        mask|=analogDirections(x,y,store.settings.deadZone);}
    if(modern(core.systemId)&&!modifiers){
        auto axis=[&](int minus,int plus){return int16_t(32767*(int(keyDown[plus])-int(keyDown[minus])));};
        if(!core.analog[0])core.analog[0]=axis(store.settings.keys[5],store.settings.keys[6]);
        if(!core.analog[1])core.analog[1]=axis(store.settings.keys[3],store.settings.keys[4]);
        if(!core.analog[2])core.analog[2]=axis(SDL_SCANCODE_J,SDL_SCANCODE_L);
        if(!core.analog[3])core.analog[3]=axis(SDL_SCANCODE_I,SDL_SCANCODE_K);
        if(keyDown[SDL_SCANCODE_Q])mask|=1u<<12;
        if(keyDown[SDL_SCANCODE_E])mask|=1u<<13;
    }
    if(turboA && ((core.frame/3)&1))mask|=1u<<8;if(turboB && ((core.frame/3)&1))mask|=1;
    // Do not send opposite directions to games that assume a physical D-pad.
    if((mask&(3u<<4))==(3u<<4))mask&=~(3u<<4);if((mask&(3u<<6))==(3u<<6))mask&=~(3u<<6);return mask;}
void App::update(double dt){
    pollBackup();if(backupJob.valid())return;
    if(core.loaded()&&core.requestedStop.load()){
        protectAuto=true;restoreAfterBoot=false;launchId.clear();stop();core.requestedStop=false;page=1;notify("O núcleo encerrou a sessão. Detalhes em "+utf8(store.root/"logs/nucleo.log")+".",true);return;
    }
    if(!launchId.empty()){advanceLaunch();return;}
    if(discSource.empty()&&!folderImport.active&&!folderImport.choices.empty()){
        auto choice=folderImport.choices.front();folderImport.choices.erase(folderImport.choices.begin());
        discSource=choice.first;discWii=choice.second;discGame.clear();discPlay=false;
    }
    if(joystick())padInput(readPad());
    if(folderImport.active){folderImport.step(store);if(!folderImport.active&&!folderCompletionShown){folderCompletionShown=true;notify("Importação concluída: "+std::to_string(folderImport.created)+" novo(s), "+std::to_string(folderImport.duplicates)+" repetido(s), "+std::to_string(folderImport.failed)+" falha(s).");if(achievements->connected())guarded([&]{achievements->scanLibrary();});}}
    achievementNotices.advance(std::clamp(dt,0.,.1));
    motionPreferenceClock+=dt;if(motionPreferenceClock>=1){refreshMotionPreference();motionPreferenceClock=0;}
    achievements->poll();
    if(noticeTime>0&&!achievementNotices.current())noticeTime-=dt;
    if(!core.loaded())return;
    bool dialogActive=dialogMode || confirmation || ui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId|ImGuiPopupFlags_AnyPopupLevel);
    bool active=page==1 && !paused && !dialogActive && !focusPause;
    if(!active){performanceClock=0;performanceFrames=0;accumulator=0;if(audio)SDL_ClearQueuedAudio(audio);return;}
    bool rewinding=core.canRewind() && store.settings.rewind && focus && shortcutHeld(ShortcutAction::Rewind) && !ui::GetIO().WantTextInput;
    if(rewinding){if(audio)SDL_ClearQueuedAudio(audio);if(!rewind.empty()){auto b=std::move(rewind.back());rewindBytes-=b.size();rewind.pop_back();core.restore(unpack(b));core.run(0,false);}accumulator=0;wasRewinding=true;return;}
    if(wasRewinding){wasRewinding=false;accumulator=0;}
    bool fast=fastForward || (focus && shortcutHeld(ShortcutAction::FastForward));int speed=fast?store.settings.speed:1;
    accumulator+=std::min(dt,.1)*speed;double interval=1./core.fps;int count=0;
    const bool playingWii=core.systemId=="wii"&&!fast;
    const int maxFrames=fast?20:playingWii?1:modern(core.systemId)?2:4;
    accumulator=std::min(accumulator,interval*(playingWii?2:maxFrames));
    const int plannedFrames=std::min(maxFrames,int(accumulator/interval));
    const auto updateBegin=SDL_GetPerformanceCounter();
    if(!fast&&!rewinding){frameHistory.addPresentation(dt*1000);if(quality.active&&quality.addTime(dt,core.gameId))notify("Medição concluída. Consulte Experiência e fluidez para ver a sugestão.");}
    while(accumulator>=interval && count<plannedFrames){++count;auto begin=SDL_GetPerformanceCounter();core.run(input(),!fast,count==plannedFrames||restoreAfterBoot);
        if(!fast)sampleCore(1000.*double(SDL_GetPerformanceCounter()-begin)/SDL_GetPerformanceFrequency());
        if(restoreAfterBoot&&core.readyForStates()&&core.videoFrames>0&&core.frame>=3)restoreAuto();
        if(audioRate!=int(std::round(core.sampleRate)))openAudio();
        achievements->frame();performanceFrames++;accumulator-=interval;
        if(audio && !fast && !core.samples.empty()){
            for(auto& sample:core.samples)sample=static_cast<int16_t>((int(sample)*store.settings.volume)/100);
            // Bound queued latency. The queue is never allowed to grow indefinitely.
            if(SDL_GetQueuedAudioSize(audio)>static_cast<unsigned>(core.sampleRate*.16*4))SDL_ClearQueuedAudio(audio);
            SDL_QueueAudio(audio,core.samples.data(),core.samples.size()*sizeof(int16_t));}
        if(core.canRewind() && store.settings.rewind && core.frame%6==0 && !fast){auto b=pack(core.snapshot());rewindBytes+=b.size();rewind.push_back(std::move(b));
            while(rewind.size()>100 || rewindBytes>32*1024*1024){rewindBytes-=rewind.front().size();rewind.pop_front();}}
        // Give the window a chance to present and process input under load.
        // Frames already run still deliver their audio, input and achievements.
        if(double(SDL_GetPerformanceCounter()-updateBegin)/SDL_GetPerformanceFrequency()>=interval*(fast?2:1))break;
    }
    core.presentVideo();
    performanceClock+=dt;if(performanceClock>=.5){emulatedFps=performanceFrames/performanceClock;performanceClock=0;performanceFrames=0;}
    if(fast && audio)SDL_ClearQueuedAudio(audio);
    store.recordPlay(core.gameId,std::min(dt,.1));session+=std::min(dt,.1);saveClock+=dt;
    if(saveClock>10){core.flushSave();store.save();saveClock=0;}
}
void App::recordPresentation(double renderMs){
    auto now=SDL_GetPerformanceCounter();
    if(presentationStamp){
        presentationClock+=double(now-presentationStamp)/SDL_GetPerformanceFrequency();
        ++presentationFrames;presentationCost+=renderMs;
        if(imageUploaded)++presentedImages;
        if(presentationClock>=.5){
            uiFps=presentationFrames/presentationClock;imageFps=presentedImages/presentationClock;
            uiRenderMs=presentationCost/presentationFrames;
            presentationClock=presentationCost=0;presentationFrames=presentedImages=0;
        }
    }
    presentationStamp=now;imageUploaded=false;
}
void App::toast(){auto& io=ui::GetIO();
    
    if(achievementNotices.current()){drawAchievementNotice();return;}
    if(noticeTime>0){ui::SetNextWindowPos({io.DisplaySize.x-24,io.DisplaySize.y-24},ImGuiCond_Always,{1,1});ui::SetNextWindowSize({std::min(550.f,io.DisplaySize.x-40),0});
        ui::PushStyleColor(ImGuiCol_WindowBg,noticeError?ImVec4(.25,.10,.15,.99):ImVec4(.12,.16,.23,.99));ui::Begin("Aviso",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoFocusOnAppearing);
        wrapped(notice);ui::End();ui::PopStyleColor();}
}
void App::drawScreen(ImVec2 size){
    size.x=std::max(1.f,size.x);size.y=std::max(1.f,size.y);auto p=ui::GetCursorScreenPos();auto d=ui::GetWindowDrawList();
    d->AddRectFilled(p,{p.x+size.x,p.y+size.y},IM_COL32(0,0,0,255),0);
    int filter=presentationFilter(store.settings.filter,core.width,core.height,modern(core.systemId)&&store.settings.efficientPresentation);
    unsigned w=core.width*(filter==3?4:1),h=core.height*(filter==3?4:1);
    bool rebuild=!frameTexture||w!=textureWidth||h!=textureHeight;
    if(rebuild){if(frameTexture)SDL_DestroyTexture(frameTexture);frameTexture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,w,h);textureWidth=w;textureHeight=h;if(!frameTexture)throw Error(SDL_GetError());}
    bool compare=page==4||page==7||page==15;
    if(!compare)originalPreviewDirty=true;
    if(compare&&(originalPreviewDirty||core.fresh||rebuild)){
        if(originalTexture){
            int tw=0,th=0;SDL_QueryTexture(originalTexture,nullptr,nullptr,&tw,&th);
            if(tw!=int(core.width)||th!=int(core.height)){SDL_DestroyTexture(originalTexture);originalTexture=nullptr;}
        }
        if(!originalTexture)originalTexture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,core.width,core.height);
        if(!originalTexture)throw Error(SDL_GetError());
        if(SDL_UpdateTexture(originalTexture,nullptr,core.pixels.data(),core.width*4))throw Error(SDL_GetError());
        SDL_SetTextureScaleMode(originalTexture,SDL_ScaleModeNearest);
        originalPreviewDirty=false;
    }
    if(core.fresh||rebuild||textureFilter!=filter||textureStrength!=store.settings.smoothing||textureColors!=store.settings.colors){
        imageUploaded=imageUploaded||core.fresh;
        const auto* source=&core.pixels;
        std::vector<uint32_t> colored;
        if(store.settings.colors!=ColorTuning{}){
            colored=tuneColors(core.pixels,store.settings.colors);source=&colored;
        }
        if(filter==3){
            auto pixels=smooth4(*source,core.width,core.height,store.settings.smoothing);
            if(SDL_UpdateTexture(frameTexture,nullptr,pixels.data(),w*4))throw Error(SDL_GetError());
        }else if(SDL_UpdateTexture(frameTexture,nullptr,source->data(),core.width*4))throw Error(SDL_GetError());
        textureFilter=filter;textureStrength=store.settings.smoothing;textureColors=store.settings.colors;core.fresh=false;
    }
    SDL_SetTextureScaleMode(frameTexture,filter==1||(filter==3&&store.settings.smoothing>0)?SDL_ScaleModeLinear:SDL_ScaleModeNearest);
    auto dpi=ui::GetIO().DisplayFramebufferScale;dpi.x=std::max(.01f,dpi.x);dpi.y=std::max(.01f,dpi.y);
    auto rect=videoRect(size.x*dpi.x,size.y*dpi.y,store.settings.videoMode,core.width,core.height,core.aspectRatio);ImVec2 sz{rect.w/dpi.x,rect.h/dpi.y},pos{p.x+rect.x/dpi.x,p.y+rect.y/dpi.y};
    auto mouse=ui::GetIO().MousePos;
    core.setPointer((mouse.x-pos.x)/sz.x,(mouse.y-pos.y)/sz.y,focus&&page==1&&!dialogMode&&!confirmation&&ui::IsWindowHovered()&&ui::IsMouseDown(0));
    d->AddImage((ImTextureID)(intptr_t)frameTexture,pos,{pos.x+sz.x,pos.y+sz.y});
    screenEffect(d,pos,sz);
    
    if(store.settings.filter==2)for(float y=pos.y;y<pos.y+sz.y;y+=std::max(2.f,sz.y/core.height))d->AddLine({pos.x,y},{pos.x+sz.x,y},IM_COL32(0,0,0,60),1);
    ui::Dummy(size);
}
SDL_Texture* App::thumbnail(const fs::path& p){auto key=utf8(p);if(thumbnails.count(key))return thumbnails[key];if(!fs::exists(p))return nullptr;
    auto b=readBytes(p,8*1024*1024);int w,h,n;if(!stbi_info_from_memory(b.data(),int(b.size()),&w,&h,&n)||w<1||h<1||w>2048||h>2048)return nullptr;auto px=stbi_load_from_memory(b.data(),b.size(),&w,&h,&n,4);if(!px)return nullptr;
    if(w>2048||h>2048){stbi_image_free(px);return nullptr;}auto t=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,w,h);if(t){SDL_UpdateTexture(t,nullptr,px,w*4);SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);SDL_SetTextureScaleMode(t,SDL_ScaleModeLinear);}stbi_image_free(px);thumbnails[key]=t;return t;}
void App::states(){
    if(!core.loaded()){wrapped("Abra um jogo para gerenciar seus estados e importar ou exportar um save .sav.");gap();if(button("Escolher jogo",{180,40},true))page=0;return;}
    auto g=store.find(core.gameId);ui::TextUnformatted(g?g->title.c_str():"Jogo atual");gap(7);
    if(button("Importar .sav",{160,38}))ask("Importar um save vai reiniciar o jogo e substituir o progresso salvo. Uma cópia .bak será mantida.",[&]{fileDialog("Importar save .sav",2,[&](const fs::path& p){core.importSave(p);resetRewind();notify("Save importado. O jogo foi reiniciado.");});});ui::SameLine();
    if(button("Exportar .sav",{160,38}))guarded([&]{core.flushSave();if(!fs::is_regular_file(store.sav(core.gameId)))throw Error("Este jogo não disponibiliza um save .sav de cartucho. Use os estados ou os arquivos próprios do núcleo na pasta de dados.");fileDialog("Exportar save .sav",3,[&](const fs::path& p){core.flushSave();atomicWrite(p,readBytes(store.sav(core.gameId)));notify("Save .sav exportado.");},g?g->title+".sav":"jogo.sav");});
    gap(8);small("O save .sav é o progresso do cartucho. Estados guardam o momento completo da emulação.");gap(12);
    int cols=std::max(1,int(ui::GetContentRegionAvail().x/230));
    if(ui::BeginTable("Slots",cols)){
        for(int slot=0;slot<=9;slot++){ui::TableNextColumn();ui::PushID(slot);ui::BeginChild("Estado",{0,249},ImGuiChildFlags_Borders|ImGuiChildFlags_AlwaysUseWindowPadding,ImGuiWindowFlags_NoScrollbar);
            ui::TextUnformatted(slot==0?"Sessão automática":("Slot "+std::to_string(slot)).c_str());bool exists=fs::exists(store.state(core.gameId,slot))||core.hasLegacySlot(slot);
            auto t=thumbnail(store.thumbnail(core.gameId,slot));float w=ui::GetContentRegionAvail().x;
            if(t){int tw=1,th=1;SDL_QueryTexture(t,nullptr,nullptr,&tw,&th);float scale=std::min(w/tw,100.f/th);auto origin=ui::GetCursorScreenPos();ImVec2 pos{origin.x+(w-tw*scale)/2,origin.y+(100-th*scale)/2};ui::GetWindowDrawList()->AddImage((ImTextureID)(intptr_t)t,pos,{pos.x+tw*scale,pos.y+th*scale});ui::Dummy({w,100});}else{auto p=ui::GetCursorScreenPos();ui::GetWindowDrawList()->AddRectFilled(p,{p.x+w,p.y+100},IM_COL32(15,20,31,255),6);ui::Dummy({w,100});}
            small(exists?"Pronto para carregar":"Nenhum estado salvo");
            if(button("Salvar",{w/2-5,32}))guarded([&]{saveSlot(slot);});ui::SameLine(0,7);ui::BeginDisabled(!exists);
            if(button("Carregar",{w/2-5,32}))ask("Carregar este estado substitui o momento atual do jogo. Continuar?",[&,slot]{loadSlot(slot);page=1;});ui::EndDisabled();ui::EndChild();ui::PopID();gap(8);}
        ui::EndTable();}
    historyPanel();
}
void App::controls(){
    
    gamepadWizard();gap(12);ui::BeginDisabled(padWizard>=0);
    wrapped("Clique em uma tecla ou botão para trocar. Se já estiver em uso, os dois comandos serão invertidos.");gap(12);
    if(ui::BeginTable("Mapa",3,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH)){
        ui::TableSetupColumn("Comando",ImGuiTableColumnFlags_WidthFixed,130);ui::TableSetupColumn("Teclado");ui::TableSetupColumn("Gamepad");ui::TableHeadersRow();
        for(int i=0;i<controlCount();i++){ui::PushID(i);ui::TableNextRow();ui::TableNextColumn();ui::AlignTextToFramePadding();ui::TextUnformatted(controlLabel(i));ui::TableNextColumn();
            auto key=remap==i?"Pressione uma tecla...":SDL_GetScancodeName(static_cast<SDL_Scancode>(store.settings.keys[i]));if(button(key,{220,33},remap==i)){remap=i;remapPad=-1;}
            ui::TableNextColumn();const char* pname=SDL_GameControllerGetStringForButton(static_cast<SDL_GameControllerButton>(store.settings.padButtons[i]));
            ui::BeginDisabled(!controller);if(button(remapPad==i?"Pressione no controle...":(pname?pname:"Botão"),{205,33},remapPad==i)){remapPad=i;remap=-1;}ui::EndDisabled();ui::PopID();}
        ui::EndTable();}
    gap(14);if(button("Restaurar controles padrão",{250,38}))guarded([&]{Settings d;store.settings.keys=d.keys;store.settings.padButtons=d.padButtons;store.save();remap=remapPad=-1;notify("Controles restaurados.");});
    gap(8);small(controller?SDL_GameControllerName(controller):"Conecte um controle compatível com SDL/XInput. Reconhecimento automático.");
    ui::EndDisabled();gap(8);gamepadMonitor();section("ATALHOS DO APLICATIVO");if(button("Personalizar atalhos",{230,36}))page=10;
    small("Escape cancela o remapeamento e sai da tela cheia. O analógico esquerdo também move o direcional.");
}
void App::settings(){auto& s=store.settings;bool changed=false;
    small(core.loaded()?"Perfil deste jogo: alterações são lembradas apenas para o título aberto.":"Padrões usados por jogos sem perfil próprio.");
    videoSettings();
    changed|=ui::Checkbox("Mostrar FPS e velocidade real",&s.showPerformance);
    section("SOM E VELOCIDADE");ui::SetNextItemWidth(330);changed|=ui::SliderInt("Volume geral",&s.volume,0,100,"%d%%");
    int speed=s.speed==2?0:s.speed==4?1:2;const char* speeds[]={"2×","4×","8×"};ui::SetNextItemWidth(200);if(ui::Combo("Aceleração",&speed,speeds,3)){s.speed=speed==0?2:speed==1?4:8;changed=true;}
    small(("Segure "+shortcutLabel(ShortcutAction::FastForward)+" ou ative Acelerar. O áudio fica silencioso durante a aceleração.").c_str());
    changed|=ui::Checkbox("Turbo A",&turboA);ui::SameLine();changed|=ui::Checkbox("Turbo B",&turboB);
    section("SESSÃO");if(ui::Checkbox("Rebobinar até aproximadamente 10 segundos",&s.rewind)){resetRewind();changed=true;}
    changed|=ui::Checkbox("Pausar quando a janela perder o foco",&s.pauseUnfocused);
    changed|=ui::Checkbox("Retomar automaticamente o último estado ao abrir o jogo",&s.autoResume);
    small("O save do cartucho é gravado a cada 10 segundos e ao fechar. Uma sessão automática é salva ao encerrar o jogo.");
    section("SENSOR SOLAR (GBA)");ui::BeginDisabled(core.loaded()&&core.systemId!="gba");ui::SetNextItemWidth(330);if(ui::SliderInt("Nível de luz",&s.solar,0,10)){core.solar(s.solar);changed=true;}small("Para jogos compatíveis com sensor de luz, como a série Boktai.");ui::EndDisabled();
    section("ARQUIVOS");if(button("Abrir pasta de dados",{230,38}))openData();ui::SameLine();if(button("Salvar agora",{165,38}))guarded([&]{core.flushSave();store.save();notify("Dados salvos.");});
    ui::PushTextWrapPos(0);ui::TextColored(muted,"%s",utf8(store.root).c_str());ui::PopTextWrapPos();
    if(changed)guarded([&]{store.save();});
}
void App::about(){
    if(auto logo=thumbnail(base/"assets/BoxEml.png")){ui::Image((ImTextureID)(intptr_t)logo,{72,72});ui::SameLine();}ui::PushFont(large);ui::TextUnformatted("Box Emulator");ui::PopFont();gap(8);
    wrapped("Box Emulator é um aplicativo nativo para organizar e jogar consoles clássicos. A interface foi criada para PC e seleciona o núcleo libretro correspondente ao sistema de cada ROM.");
    section("VERSÃO " BOXEML_VERSION);ui::Text("Núcleo: %s %s",core.name.c_str(),core.version.c_str());ui::Text("Interface: C++17, SDL2 e Dear ImGui");ui::TextUnformatted("Autor do aplicativo: @joaorizzo0112");
    gap(12);if(button("Meu GitHub",{170,38}))SDL_OpenURL("https://github.com/joaorizzo0112");ui::SameLine();if(button("Projeto mGBA",{170,38}))SDL_OpenURL("https://mgba.io");
    section("O QUE ESTÁ INCLUÍDO");wrapped("Biblioteca local, favoritos, busca, ZIP, save do cartucho, 9 slots e estado automático, rebobinar, velocidade 2×/4×/8×, controles remapeáveis, gamepad, turbo, filtros, áudio, sensor solar, cheats e capturas PNG.");
    section("ESCOPO DESTA VERSÃO");wrapped("Os jogos abrem nesta janela com os núcleos incluídos. Os modos DS e 3DS permitem ampliar e alternar as telas pelo menu Vídeo ou pelos atalhos. Cabo link e multiplayer, sincronização em nuvem, gravação de vídeo e patches IPS/UPS ainda não estão implementados. O sensor de movimento e os acessórios especiais não são expostos pela interface. Compatibilidade com jogos e códigos depende do núcleo e da ROM.");
    section("DADOS E LICENÇAS");wrapped("Seus jogos e saves ficam no computador. O pacote inclui Neon Field, uma demonstração homebrew original com código-fonte. Adicione suas próprias mídias pela biblioteca. Nenhuma BIOS ou ROM comercial é distribuída. As licenças e a referência ao código-fonte do núcleo estão na pasta licenses.");
}
void App::cheats(){ui::SetNextWindowSize({625,0},ImGuiCond_Appearing);if(ui::BeginPopupModal("Cheats",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
    wrapped("Códigos GameShark/Action Replay ou CodeBreaker. Use uma linha por par de código. A compatibilidade depende da ROM e da região.");gap();
    for(size_t i=0;i<cheatList.size();i++){ui::PushID(int(i));auto& c=cheatList[i];if(ui::Checkbox(c.name.c_str(),&c.enabled))guarded([&]{core.applyCheats(cheatList);for(auto& c:cheatList)if(c.enabled)achievements->blockCheats();store.saveCheats(core.gameId,cheatList);});ui::SameLine();
        if(button("Remover")){cheatList.erase(cheatList.begin()+i);guarded([&]{core.applyCheats(cheatList);for(auto& c:cheatList)if(c.enabled)achievements->blockCheats();store.saveCheats(core.gameId,cheatList);});ui::PopID();break;}ui::PopID();}
    ui::Separator();ui::SetNextItemWidth(560);ui::InputTextWithHint("##nome","Nome do código",cheatName,sizeof cheatName);
    ui::InputTextMultiline("##codigo",cheatCode,sizeof cheatCode,{560,110});
    if(button("Adicionar código",{180,38},true))guarded([&]{std::string clean;if(!validCheat(cheatCode,clean))throw Error("Use linhas com 8 + 4 ou 8 + 8 dígitos hexadecimais.");
        if(cheatList.size()>=128)throw Error("Limite de 128 códigos por jogo.");cheatList.push_back({cheatName[0]?cheatName:"Código "+std::to_string(cheatList.size()+1),cheatCode,true});
        core.applyCheats(cheatList);for(auto& c:cheatList)if(c.enabled)achievements->blockCheats();store.saveCheats(core.gameId,cheatList);cheatName[0]=cheatCode[0]=0;notify("Código adicionado.");});ui::SameLine();if(button("Fechar",{120,38}))ui::CloseCurrentPopup();
    ui::EndPopup();}}
void App::fileDialog(const std::string& title,int mode,std::function<void(const fs::path&)> action,std::string filename){
    for(char& c:filename)if(c=='/'||c=='\\'||c==':'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|')c='_';
#ifdef _WIN32
    if(!experience.tvMode){
        if(mode==5){openFolderDialog(title,std::move(action));return;}
        std::vector<wchar_t> selected(32768,0);auto initial=path(filename).wstring();
        std::copy_n(initial.c_str(),std::min(initial.size(),selected.size()-1),selected.data());
        auto nativeTitle=path(title).wstring(),nativeDir=dialogDir.wstring();
        SDL_SysWMinfo info{};SDL_VERSION(&info.version);SDL_GetWindowWMInfo(window,&info);
        OPENFILENAMEW ofn{};ofn.lStructSize=sizeof(ofn);ofn.hwndOwner=info.subsystem==SDL_SYSWM_WINDOWS?info.info.win.window:nullptr;
        ofn.lpstrFilter=mode==1?L"Jogos de consoles clássicos\0*.gba;*.gb;*.gbc;*.nes;*.unf;*.unif;*.fds;*.sfc;*.smc;*.sms;*.gg;*.sg;*.sg1000;*.a26;*.a78;*.lnx;*.ngp;*.ngc;*.ngpc;*.pce;*.32x;*.zip;*.bin;*.rom;*.n64;*.z64;*.v64;*.cue;*.img;*.iso;*.chd;*.m3u;*.elf;*.exe;*.pbp;*.cso;*.wbfs;*.rvz;*.dol;*.nds;*.dsi;*.ids;*.3ds;*.3dsx;*.cci;*.cxi\0Todos os arquivos\0*.*\0":mode==4?L"Imagens PNG ou JPG\0*.png;*.jpg;*.jpeg\0":mode==6?L"Captura PNG (*.png)\0*.png\0":mode==7?L"BIOS\0*.bin;*.rom;*.img;*.txt\0Todos os arquivos\0*.*\0":L"Save de cartucho (*.sav)\0*.sav\0";
        if(mode==8||mode==9)ofn.lpstrFilter=L"Backup BoxEml (*.zip)\0*.zip\0";
        ofn.lpstrFile=selected.data();ofn.nMaxFile=static_cast<DWORD>(selected.size());ofn.lpstrTitle=nativeTitle.c_str();ofn.lpstrInitialDir=nativeDir.c_str();
        ofn.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|((mode==3||mode==6||mode==9)?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
        if(mode==3||mode==6||mode==9)ofn.lpstrDefExt=mode==9?L"zip":mode==3?L"sav":L"png";
        if(audio)SDL_ClearQueuedAudio(audio);accumulator=0;
        BOOL chosen=(mode==3||mode==6||mode==9)?GetSaveFileNameW(&ofn):GetOpenFileNameW(&ofn);
        if(chosen){auto p=fs::path(selected.data());dialogDir=p.parent_path();guarded([&]{action(p);});}
        else if(CommDlgExtendedError())notify("Não foi possível abrir o seletor de arquivos do Windows.",true);
        return;
    }
#endif
    dialogTitle=title;dialogMode=mode;dialogAction=std::move(action);std::snprintf(dialogPath,sizeof dialogPath,"%s",utf8(dialogDir).c_str());
    std::snprintf(dialogName,sizeof dialogName,"%s",filename.c_str());}
void App::openFolderDialog(const std::string& title,std::function<void(const fs::path&)> action){
    if(experience.tvMode){fileDialog(title,5,std::move(action));return;}
#ifdef _WIN32
    HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    IFileOpenDialog* dialog=nullptr;HRESULT result=CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_IFileOpenDialog,reinterpret_cast<void**>(&dialog));
    fs::path selected;
    if(SUCCEEDED(result)&&dialog){FILEOPENDIALOGOPTIONS options{};dialog->GetOptions(&options);dialog->SetOptions(options|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_NOCHANGEDIR);auto caption=path(title).wstring();dialog->SetTitle(caption.c_str());
        SDL_SysWMinfo wm{};SDL_VERSION(&wm.version);SDL_GetWindowWMInfo(window,&wm);if(audio)SDL_ClearQueuedAudio(audio);accumulator=0;
        result=dialog->Show(wm.subsystem==SDL_SYSWM_WINDOWS?wm.info.win.window:nullptr);
        if(SUCCEEDED(result)){IShellItem* item=nullptr;if(SUCCEEDED(dialog->GetResult(&item))&&item){PWSTR name=nullptr;if(SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&name))&&name){selected=fs::path(name);CoTaskMemFree(name);}item->Release();}}
        dialog->Release();
    }
    if(SUCCEEDED(init))CoUninitialize();if(!selected.empty()){dialogDir=selected;guarded([&]{action(selected);});}
    else if(FAILED(result)&&result!=HRESULT_FROM_WIN32(ERROR_CANCELLED))notify("Não foi possível abrir o seletor de pastas do Windows.",true);
#else
    (void)title;(void)action;
#endif
}
void App::dialogs(){
    if(confirmation){ui::OpenPopup("Confirmar");ui::SetNextWindowSize({500,0},ImGuiCond_Appearing);
        if(ui::BeginPopupModal("Confirmar",nullptr,ImGuiWindowFlags_AlwaysAutoResize)){wrapped(confirmLabel);gap();bool yes=button("Continuar",{150,38},true);ui::SameLine();bool no=button("Cancelar",{150,38})||cancelPopup;cancelPopup=false;
            if(yes||no){auto action=std::move(confirmation);confirmation=nullptr;ui::CloseCurrentPopup();if(yes)guarded(action);}ui::EndPopup();}}
    if(!dialogMode)return;ui::OpenPopup("Arquivos");ui::SetNextWindowSize({750,540},ImGuiCond_Appearing);
    if(ui::BeginPopupModal("Arquivos",nullptr,ImGuiWindowFlags_NoResize)){
        if(cancelPopup){cancelPopup=false;dialogMode=0;dialogAction=nullptr;ui::CloseCurrentPopup();ui::EndPopup();return;}
        ui::PushFont(large);ui::TextUnformatted(dialogTitle.c_str());ui::PopFont();small(dialogMode==1?("Consoles integrados: "+romExtensions()+". Para .bin/.rom, selecione o console no filtro da biblioteca."):dialogMode==4?"Escolha uma imagem PNG ou JPG para a capa.":dialogMode==5?"Entre na pasta e clique em Selecionar pasta, ou informe um caminho completo.":dialogMode==6?"Escolha o destino da captura PNG.":dialogMode==7?"Selecione a BIOS do seu console.":(dialogMode==8||dialogMode==9)?"Selecione um backup ZIP do BoxEml.":"Selecione um arquivo de save .sav.");
        ui::SetNextItemWidth(575);bool enter=ui::InputText("##pasta",dialogPath,sizeof dialogPath,ImGuiInputTextFlags_EnterReturnsTrue);ui::SameLine();bool go=button("Ir",{80,37});
        if(enter||go)guarded([&]{auto p=path(dialogPath);if(!fs::is_directory(p))throw Error("Essa pasta não existe.");dialogDir=p;});
        if(button("Pasta anterior",{150,32})){auto p=dialogDir.parent_path();if(!p.empty()){dialogDir=p;std::snprintf(dialogPath,sizeof dialogPath,"%s",utf8(p).c_str());}}
        ui::SameLine();if(button("Pasta do aplicativo",{200,32})){dialogDir=base;std::snprintf(dialogPath,sizeof dialogPath,"%s",utf8(base).c_str());}
        ui::BeginChild("Lista arquivos",{0,295},ImGuiChildFlags_Borders);std::error_code ec;std::vector<fs::directory_entry> files;
        for(auto it=fs::directory_iterator(dialogDir,fs::directory_options::skip_permission_denied,ec);!ec && it!=fs::directory_iterator();it.increment(ec)){auto& f=*it;auto ex=lower(utf8(f.path().extension()));if(f.is_directory(ec)|| (dialogMode==1?(romCandidate(f.path())||ex==".bin"||ex==".rom"):dialogMode==5?false:dialogMode==4?(ex==".png"||ex==".jpg"||ex==".jpeg"):dialogMode==6?ex==".png":(dialogMode==8||dialogMode==9)?ex==".zip":dialogMode==7?(ex==".bin"||ex==".rom"||ex==".img"||ex==".txt"):ex==".sav"))files.push_back(f);if(files.size()>5000)break;}
        std::sort(files.begin(),files.end(),[](auto& a,auto& b){std::error_code ea,eb;bool x=a.is_directory(ea),y=b.is_directory(eb);return x!=y?x>y:lower(utf8(a.path().filename()))<lower(utf8(b.path().filename()));});
        fs::path next;
        for(auto& f:files){bool dir=f.is_directory(ec);auto name=utf8(f.path().filename());auto label=(dir?"[Pasta]  ":"         ")+name;
            if(ui::Selectable(label.c_str(),!dir&&name==dialogName,ImGuiSelectableFlags_AllowDoubleClick)){if(dir)next=f.path();else std::snprintf(dialogName,sizeof dialogName,"%s",name.c_str());}}
        ui::EndChild();if(!next.empty()){dialogDir=next;std::snprintf(dialogPath,sizeof dialogPath,"%s",utf8(next).c_str());}
        ui::SetNextItemWidth(445);ui::InputTextWithHint("##arquivo",dialogMode==3?"Nome para exportar.sav":dialogMode==6?"Nome para exportar.png":dialogMode==5?"Pasta atual ou caminho completo":"Nome do arquivo ou caminho completo",dialogName,sizeof dialogName);
        ui::SameLine();
        bool accept=button((dialogMode==3||dialogMode==6||dialogMode==9)?"Exportar":dialogMode==5?"Selecionar pasta":"Selecionar",{135,38},true);ui::SameLine();bool cancel=button("Cancelar",{100,38});
        if(cancel){dialogMode=0;dialogAction=nullptr;ui::CloseCurrentPopup();}
        if(accept)guarded([&]{if(!dialogName[0]&&dialogMode!=5)throw Error("Selecione um arquivo.");auto p=dialogMode==5&&!dialogName[0]?dialogDir:path(dialogName);if(p.is_relative())p=dialogDir/p;
            if(dialogMode==3 && lower(utf8(p.extension()))!=".sav")p+=".sav";
            if(dialogMode==9 && lower(utf8(p.extension()))!=".zip")p+=".zip";
            if(dialogMode==6 && lower(utf8(p.extension()))!=".png")p+=".png";
            if(dialogMode==5&&!fs::is_directory(p))throw Error("Pasta não encontrada.");
            if(dialogMode!=3&&dialogMode!=5&&dialogMode!=6&&dialogMode!=9&&!fs::is_regular_file(p))throw Error("Arquivo não encontrado.");
            auto action=std::move(dialogAction);bool overwrite=(dialogMode==3||dialogMode==6||dialogMode==9)&&fs::exists(p);dialogMode=0;ui::CloseCurrentPopup();
            if(overwrite)ask("Este arquivo já existe. Deseja substituí-lo?",[action,p]{action(p);});else action(p);});
        ui::EndPopup();}
}
}
