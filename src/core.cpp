#include "core.hpp"
#include "engine.hpp"
#include "firmware.hpp"
#include "session_guard.hpp"
#include <chrono>
#include <cmath>
#include "miniz/miniz.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

namespace ad {
bool provideVfs(retro_vfs_interface_info*,bool);
std::vector<uint8_t> readLegacyState(const fs::path&);
namespace {
constexpr size_t maxState=256u*1024u*1024u;
constexpr size_t maxSave=64u*1024u*1024u;
template<class T> void optionDefaults(std::map<std::string,std::string>& values,const T* def){
    for(;def&&def->key;++def){
        auto value=def->default_value?def->default_value:def->values[0].value;
        if(value) values[def->key]=value;
    }
}
retro_time_t nowUsec(){
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
}
Core* Core::current=nullptr;
Core::Core(Store& s,const fs::path& dir):store(s),coreDirectory(dir){current=this;systemDirectory=utf8(s.systemDir);saveDirectory=utf8(s.savesDir);openCore("mgba");}
void Core::closeCore(){
    {GlVideo::Scope scope(gl);gl.notifyDestroy();if(initialized){logCore("Desinicializando o núcleo: "+engineId);fn_retro_deinit();initialized=false;logCore("Núcleo desinicializado.");}}
    gl.close();frameTime={};if(handle){logCore("Liberando a biblioteca do núcleo.");SDL_UnloadObject(handle);handle=nullptr;logCore("Biblioteca do núcleo liberada.");}
    pendingHardwareVideo=false;captureHardwareVideo=true;
    memoryMap.clear();rc_libretro_memory_destroy(&achievementMemory);memoryDirty=true;options.clear();disk={};rotation=0;format=RETRO_PIXEL_FORMAT_0RGB1555;
}
void Core::unloadContent(){
    GlVideo::Scope scope(gl);pendingHardwareVideo=false;
    if(engineId=="ppsspp"&&loaded()&&!pspReady&&!requestedStop){
        // Its loader starts asynchronously and still uses the draw context.
        // Finish that boot before context_destroy can release its resources.
        logCore("PSP: aguardando a inicialização antes de liberar o renderizador.");
        captureHardwareVideo=false;wantAudio=false;buttons=0;
        for(unsigned n=0;n<10000&&!pspReady&&!requestedStop;++n){gl.beginFrame();fn_retro_run();++frame;SDL_PumpEvents();SDL_Delay(1);}
        samples.clear();pendingHardwareVideo=false;
        if(!pspReady&&!requestedStop)throw Error("O PSP ainda está inicializando. Aguarde alguns instantes e feche novamente.");
    }
    // LRPS2's context_destroy pauses its CPU thread and freezes the GS.
    // retro_unload_game joins that thread and releases VM memory. Destroying
    // graphics afterwards can wait forever for a thread that has already exited.
    // Keep the GL context alive through unload/deinit, but notify exactly once
    // while the PS2 VM and renderer still exist. PPSSPP likewise deletes its
    // context object inside retro_unload_game; its callback needs that object.
    if(engineId=="pcsx2"||engineId=="ppsspp"){
        logCore(std::string(engineId=="pcsx2"?"PS2":"PSP")+": liberando os recursos gráficos antes de encerrar a máquina virtual.");
        gl.notifyDestroy();
        logCore(std::string(engineId=="pcsx2"?"PS2":"PSP")+": recursos gráficos liberados; encerrando a máquina virtual.");
    }
    fn_retro_unload_game();
    logCore("Mídia encerrada pelo núcleo: "+engineId);
}
void Core::openCore(const std::string& id){
    if(handle&&engineId==id)return;if(handle)closeCore();engineId=id;current=this;
#ifdef _WIN32
    auto file=coreDirectory/(id+"_libretro.dll");
#else
    auto file=coreDirectory/(id+"_libretro.so");
#endif
    handle=SDL_LoadObject(utf8(file).c_str());if(!handle)throw Error("Não foi possível carregar o núcleo "+id+". Extraia o pacote completo, incluindo a pasta cores.\n"+std::string(SDL_GetError()));
    try{
#define AD_LOAD(n) fn_##n=reinterpret_cast<decltype(fn_##n)>(SDL_LoadFunction(handle,#n));if(!fn_##n)throw Error("Núcleo incompatível: " #n);
        AD_RETRO_FUNCTIONS(AD_LOAD)
#undef AD_LOAD
        if(fn_retro_api_version()!=RETRO_API_VERSION)throw Error("Versão de API do núcleo incompatível.");
        fn_retro_set_environment(environment);fn_retro_set_video_refresh(video);fn_retro_set_audio_sample(audioSample);fn_retro_set_audio_sample_batch(audioBatch);
        fn_retro_set_input_poll(poll);fn_retro_set_input_state(input);fn_retro_init();initialized=true;
        retro_system_info info{};fn_retro_get_system_info(&info);name=info.library_name?info.library_name:id;version=info.library_version?info.library_version:"";needFullPath=info.need_fullpath;
    }catch(...){closeCore();throw;}
}
Core::~Core(){try{unload();}catch(...){}closeCore();current=nullptr;}
bool Core::canRewind() const { return !modern(systemId)||systemId=="ps1"; }
void Core::configure(const Game& g,bool softwareVideo) {
    requestedStop=false;pspReady=false;overrides.clear(); dsiMode=useDsiMode(store,g); view={}; analog={};pointerPressed=false;
    fs::path saves=store.savesDir,systemFiles=store.systemDir;
    if(modern(g.system)){
        auto dir=sessionDir(store,g);
        saves=dir/"saves";
        fs::create_directories(saves);
        auto prefs=readJson(dir/"profile.json",json::object());
        view.layout=std::clamp(prefs.value("screenLayout",0),0,2);
        view.single=prefs.value("singleScreen",false);
        view.bottomFirst=prefs.value("bottomFirst",false);
        if(g.system=="ps1"){
            bool dynarec=prefs.value("ps1Dynarec",false);
            overrides["pcsx_rearmed_drc"]=dynarec?"enabled":"disabled";
            logCore(dynarec?"PS1 CPU: recompilador":"PS1 CPU: interpretador compatível");
            auto biosDir=selectedPs1Directory(store);
            if(biosDir.empty())overrides["pcsx_rearmed_bios"]="HLE";else systemFiles=biosDir;
        }
        if(g.system=="psp"){
            pspData(coreDirectory.parent_path(),store.systemDir);
            overrides["ppsspp_backend"]=softwareVideo?"none":"auto";
            overrides["ppsspp_internal_resolution"]="480x272";
            overrides["ppsspp_cpu_core"]="JIT";
            overrides["ppsspp_frameskip"]="disabled";
            overrides["ppsspp_auto_frameskip"]="disabled";
            logCore("PSP: PPSSPP integrado; arquivos de suporte instalados, sem BIOS externa.");
        }
        if(g.system=="wii") {
            dolphinData(coreDirectory.parent_path(),store.systemDir);
            overrides["dolphin_efb_scale"]="1";
            overrides["dolphin_renderer"]="Hardware";
            if(prefs.value("softwareVideo",false)){
                prefs.erase("softwareVideo");
                writeJson(dir/"profile.json",prefs);
                logCore("Wii: preferência antiga de vídeo por software migrada para OpenGL.");
            }
            logCore("Wii: renderização Hardware / OpenGL.");
            overrides["dolphin_ir_mode"]="0";
        }
        if(g.system=="ps2"){
            logCore("PS2: interface de arquivos com seek por status (sucesso = 0), tell/size em 64 bits.");
            auto db=store.systemDir/"pcsx2/resources/GameIndex.yaml";
            fs::create_directories(db.parent_path());
            if(!fs::exists(db))fs::copy_file(coreDirectory.parent_path()/"assets/engine/GameIndex.yaml",db);
            overrides["pcsx2_renderer"]=(softwareVideo||prefs.value("softwareVideo",false))?"Software":"OpenGL";
            overrides["pcsx2_bios"]=utf8(configuredPart(store,Part::Ps2).file.filename());
        }
        if(g.system=="nds"||g.system=="dsi"){
            if(dsiMode)prepareDsCompatibility(coreDirectory.parent_path(),store);
            overrides["melonds_console_mode"]=dsiMode?"dsi":"ds";
            overrides["melonds_touch_mode"]="touch";
            overrides["melonds_number_of_screen_layouts"]="1";
            overrides["melonds_screen_layout1"]="top-bottom";
            overrides["melonds_screen_gap"]="0";
            overrides["melonds_show_current_layout"]="disabled";
            if(fs::is_regular_file(store.systemDir/"melonDS DS/firmware.bin"))
                overrides["melonds_firmware_nds_path"]="melonDS DS/firmware.bin";
            if(dsiMode){
                overrides["melonds_firmware_dsi_path"]="melonDS DS/dsi_firmware.bin";
                overrides["melonds_dsi_nand_path"]="melonDS DS/dsi_nand.bin";
            }
        }
        if(wideTop()){
            overrides["citra_is_new_3ds"]=g.system=="n3ds"?"New 3DS":"Old 3DS";
            overrides["citra_layout_option"]="Default Top-Bottom Screen";
            overrides["citra_resolution_factor"]="1x (Native)";
            overrides["citra_use_libretro_save_path"]="LibRetro Default";
            overrides["citra_touch_touchscreen"]="enabled";
            overrides["citra_mouse_touchscreen"]="disabled";
            auto keys=store.systemDir/"Citra/sysdata/aes_keys.txt";
            if(fs::is_regular_file(keys)){
                auto dest=saves/"Citra/sysdata/aes_keys.txt";
                auto original=readBytes(keys,1024*1024);
                auto bytes=citraKeys(original);
                if(bytes!=original)logCore("Chaves 3DS: cópia de execução adaptada aos campos aceitos pelo Citra.");
                if(!fs::is_regular_file(dest)||readBytes(dest,1024*1024)!=bytes)atomicWrite(dest,bytes);
            }
        }
    }
    saveDirectory=fs::absolute(saves).generic_u8string();
    systemDirectory=fs::absolute(systemFiles).generic_u8string();
    auto graphical=store.settingsForGame(g.id).graphics;
    appliedGraphics=graphicsCoreOptions(g.system,graphical,softwareVideo);
    for(const auto& option:appliedGraphics)overrides[option.first]=option.second;
    if(graphical.enabled&&graphicsSupported(g.system)){
        auto effective=boundedGraphics(graphical,g.system);
        logCore("Perfil gráfico: "+std::to_string(effective.preset)+" · resolução "+std::to_string((effective.software||softwareVideo)?1:effective.resolution)+"x");
    }
    if(g.system=="sega32x")overrides["picodrive_input1"]="6 button pad";
}
void Core::load(const std::string& id,bool softwareVideo) {
    unload();
    auto metadata=store.find(id);
    if(!metadata)throw Error("Jogo não encontrado.");
    systemId=metadata->system;const auto& system=systemInfo(systemId);
    if(system.firmware[0]){
        auto firmware=store.systemDir/system.firmware;
        if(!fs::is_regular_file(firmware)||fs::file_size(firmware)!=system.firmwareSize)
            throw Error("Para "+std::string(system.name)+", adicione sua BIOS "+system.firmware+" em Sistemas e BIOS.");
    }
    auto why=needsFirmware(store,*metadata);if(!why.empty())throw Error(why);
    if(handle && (modern(systemId)||engineId!=system.core))closeCore();
    configure(*metadata,softwareVideo);
    auto rom=fs::absolute(store.rom(id));
    if(systemId=="ps2" && rom.extension()!=".elf")identifyMedia(rom,"ps2");
    if(systemId=="ps1"){
        const auto dir=sessionDir(store,*metadata)/"discos";
        std::vector<fs::path> sources{rom};for(auto& disc:metadata->discs)sources.push_back(path(disc));
        std::string playlist;unsigned number=0;
        for(auto& source:sources){
            if(!fs::is_regular_file(source))throw Error("Disco ausente: "+utf8(source));
            auto prepared=preparePs1Media(source,dir/std::to_string(number++));
            auto line=prepared.lexically_relative(dir).generic_u8string();if(line.empty()||line.size()>900)throw Error("Caminho de disco muito longo.");if(line.find_first_of("\r\n")!=std::string::npos)throw Error("Nome de disco inválido.");
            playlist+=line+"\n";if(number==1)rom=prepared;
        }
        if(sources.size()>1){rom=dir/"grupo.m3u";atomicWrite(rom,{playlist.begin(),playlist.end()},false);}
    }
    if(!fs::is_regular_file(rom))throw Error("Arquivo do jogo ausente: "+utf8(rom));
    romPath=rom.generic_u8string();contentDir=rom.parent_path().generic_u8string();
    contentName=utf8(rom.stem());contentExt=utf8(rom.extension());if(!contentExt.empty())contentExt.erase(0,1);
    std::transform(contentExt.begin(),contentExt.end(),contentExt.begin(),[](unsigned char c){return char(std::tolower(c));});
    logCore("Arquivo original: "+store.rom(id).u8string());
    logCore("Arquivo entregue ao núcleo: "+romPath);
    if(systemId=="ps2"){
        const bool software=overrides.at("pcsx2_renderer")=="Software";
        gl.isolateBinaryCache(true);
        logCore(std::string("PS2: renderização ")+(software?"Software":"OpenGL")+"; cache binário de shaders isolado por compatibilidade.");
        gl.prepareOpenGL(software?3:4,3);
    }
    else if(wideTop())gl.prepareOpenGL(4,3);
    else if(systemId=="wii")gl.prepareOpenGL();
    else if(systemId=="psp"&&!(appliedGraphics.count("ppsspp_backend")&&appliedGraphics.at("ppsspp_backend")=="none")&&!softwareVideo)gl.prepareOpenGL(3,3);
    else if(appliedGraphics.count("melonds_render_mode")&&appliedGraphics.at("melonds_render_mode")=="opengl")
        gl.prepareOpenGL(3,2);
    logCore("Carregando a biblioteca do núcleo: "+std::string(system.core));
    openCore(system.core);
    if(!needFullPath)romData=readBytes(rom,systemId=="nds"||systemId=="dsi"?size_t(512)*1024*1024:64*1024*1024);
    retro_game_info game{romPath.c_str(),needFullPath?nullptr:romData.data(),romData.size(),nullptr};
    gameExt={};gameExt.full_path=romPath.c_str();gameExt.dir=contentDir.c_str();
    gameExt.name=contentName.c_str();gameExt.ext=contentExt.c_str();gameExt.data=game.data;
    gameExt.size=game.size;gameExt.persistent_data=!needFullPath;
    memoryDirty=true;
    bool contentLoaded=false;
    try{
        logCore("Iniciando o carregamento da mídia pelo núcleo.");
        contentLoaded=fn_retro_load_game(&game);
        logCore(contentLoaded?"Mídia aceita pelo núcleo.":"Mídia recusada pelo núcleo.");
        if(!contentLoaded){
            std::string why=systemId=="ps1"?" Não foi possível ler o programa de inicialização do PS1 nas faixas do disco."
                :systemId=="ps2"?" Confira a imagem do disco e a BIOS em Sistemas e BIOS."
                :systemId=="wii"?" Confira a integridade da imagem RVZ, WBFS ou ISO.":"";
            throw Error(std::string(system.core)+" recusou "+utf8(store.rom(id).filename())+"."+why+" Detalhes em "+utf8(store.root/"logs/nucleo.log")+".");
        }
        gameId=id;frame=videoFrames=videoReadbacks=0;videoReadbackMs=0;pendingHardwareVideo=false;captureHardwareVideo=true;width=system.width;height=system.height;aspectRatio=system.aspect;
        pixels.assign(size_t(width)*height,0xFF101522);fresh=true;
        retro_system_av_info av{};fn_retro_get_system_av_info(&av);
        fps=av.timing.fps>1?av.timing.fps:60;sampleRate=av.timing.sample_rate>1000?av.timing.sample_rate:44100;
        if(av.geometry.aspect_ratio>0)aspectRatio=av.geometry.aspect_ratio;
        if(rotation%2)aspectRatio=1/aspectRatio;
        gl.initialize(std::max(av.geometry.base_width,av.geometry.max_width),std::max(av.geometry.base_height,av.geometry.max_height));
        GlVideo::Scope scope(gl);
        unsigned device=RETRO_DEVICE_JOYPAD;
        if(systemId=="ps1")device=RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_ANALOG,1);
        if(systemId=="wii"){
            device=wiiDevice(store,*metadata);
        }
        fn_retro_set_controller_port_device(0,device);
        if(fs::is_regular_file(store.sav(id))){
            auto n=fn_retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
            auto p=fn_retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
            if(p&&n){
                auto b=modern(systemId)?readLegacyState(store.sav(id)):readBytes(store.sav(id),maxSave);
                if(b.size()>n)throw Error("Save incompatível. O arquivo anterior foi preservado.");
                std::memcpy(p,b.data(),b.size());
            }else if(!modern(systemId))throw Error("Save incompatível. O arquivo anterior foi preservado.");
        }
        applyCheats(store.cheats(id));
    }catch(...){
        if(contentLoaded)unloadContent();
        gameId.clear();closeCore();romData.clear();throw;
    }
}
void Core::unload(){
    if(!loaded())return;
    flushSave();
    unloadContent();
    gameId.clear();samples.clear();pendingHardwareVideo=false;
    memoryMap.clear();rc_libretro_memory_destroy(&achievementMemory);memoryDirty=true;
    if(modern(systemId))closeCore();
    romData.clear();dualImage.clear();
}
void Core::flushSave(){if(!loaded())return;auto n=fn_retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);auto p=fn_retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    if(!p || !n || n>maxSave)return;
    auto writeSave=[&](const std::vector<uint8_t>& b){auto file=store.sav(gameId);if(fs::exists(file) && readBytes(file,maxSave)==b)return;store.archive(gameId,file,"Save do cartucho");atomicWrite(file,b);};
    // The pinned mGBA adapter exposes a delayed SRAM mapping after unserialize.
    // Its state extdata clones live cartridge RAM, including pending writes. Reading
    // that bounded record avoids losing a save when closing immediately after a state.
    std::vector<uint8_t> state;if(systemId=="gba"&&engineId=="mgba")state=snapshot();auto u32=[&](size_t off){return uint32_t(state[off])|(uint32_t(state[off+1])<<8)|(uint32_t(state[off+2])<<16)|(uint32_t(state[off+3])<<24);};
    if(systemId=="gba"&&engineId=="mgba"&&state.size()>0x61000+16 && (u32(0)&0xFF000000)==0x01000000){
        for(size_t at=0x61000;at+16<=state.size() && at<0x61400;at+=16){auto tag=u32(at),size=u32(at+4);uint64_t offset=u32(at+8)|(uint64_t(u32(at+12))<<32);
            if(!tag)break;
            if(tag==2){if(size>1024*1024 || !size || offset<at+16 || offset>state.size() || size>state.size()-offset)throw Error("O núcleo retornou um save inválido. O arquivo anterior foi preservado.");
                writeSave({state.begin()+offset,state.begin()+offset+size});return;}
        }
    }
    auto b=static_cast<uint8_t*>(p);writeSave({b,b+n});
}
void Core::importSave(const fs::path& file) {
    if(!loaded())throw Error("Abra um jogo antes de importar seu save.");
    auto b=readBytes(file,maxSave);size_t n=fn_retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if(!n||!fn_retro_get_memory_data(RETRO_MEMORY_SAVE_RAM))throw Error("Este jogo/núcleo não expõe um save .sav de cartucho. Use os estados ou os arquivos próprios do núcleo.");
    if(b.empty() || b.size()>n)throw Error("O tamanho desse .sav não é compatível com o jogo aberto.");
    flushSave();store.archive(gameId,store.sav(gameId),"Antes de importar .sav");atomicWrite(store.sav(gameId),b);auto id=gameId;
    // Avoid the old in-memory save overwriting the imported file during unload.
    unloadContent();gameId.clear();if(modern(systemId))closeCore();romData.clear();load(id);if(resetAchievements)resetAchievements();
    for(auto ext:{".state",".png",".rap"}){auto p=store.state(id,0);p.replace_extension(ext);fs::remove(p);}
}
void Core::run(uint16_t b,bool audio,bool captureVideo){if(!loaded())return;GlVideo::Scope scope(gl);gl.beginFrame();buttons=b;wantAudio=audio;captureHardwareVideo=captureVideo;samples.clear();
    if(frameTime.callback)frameTime.callback(static_cast<retro_usec_t>(1000000./fps));
    fn_retro_run();frame++;if(captureVideo)presentVideo();}
void Core::presentVideo(){
    if(!loaded()||!pendingHardwareVideo)return;
    GlVideo::Scope scope(gl);pendingHardwareVideo=false;
    auto begin=SDL_GetPerformanceCounter();
    bool ok=gl.read(pendingVideoWidth,pendingVideoHeight,pixels);
    videoReadbackMs=1000.*double(SDL_GetPerformanceCounter()-begin)/SDL_GetPerformanceFrequency();
    videoReadbacks++;
    if(ok){width=pendingVideoWidth;height=pendingVideoHeight;finishFrame();}
}
void Core::reset(){if(loaded()){if(!readyForStates())throw Error("Aguarde a inicialização do PSP antes de reiniciar.");GlVideo::Scope scope(gl);pendingHardwareVideo=false;if(resetAchievements)resetAchievements();fn_retro_reset();frame=0;samples.clear();}}
std::vector<uint8_t> Core::snapshot(){if(!loaded())throw Error("Abra um jogo primeiro.");if(!readyForStates())throw Error("Aguarde a inicialização do PSP antes de salvar um estado.");GlVideo::Scope scope(gl);auto n=fn_retro_serialize_size();
    if(!n || n>maxState)throw Error("O núcleo não disponibilizou um estado válido.");
    std::vector<uint8_t>b(n);if(!fn_retro_serialize(b.data(),b.size()))throw Error("Falha ao criar estado.");return b;}
void Core::restore(const std::vector<uint8_t>& b){GlVideo::Scope scope(gl);pendingHardwareVideo=false;if(!loaded() || b.empty() || !fn_retro_unserialize(b.data(),b.size()))throw Error("Não foi possível carregar o estado.");samples.clear();memoryDirty=true;if(resetAchievements)resetAchievements();}
void Core::saveState(int slot) {
    if(!supportsStates())throw Error("No DSi, salve pelo menu do próprio jogo.");
    auto b=snapshot();json meta={{"rom",gameId},{"core",version},{"engine",engineId},{"system",systemId},{"disc",diskIndex()},{"size",b.size()},{"crc",mz_crc32(0,b.data(),b.size())}};
    if(modern(systemId)){
        mz_ulong size=mz_compressBound(b.size());
        std::vector<uint8_t> compressed(size);
        if(mz_compress2(compressed.data(),&size,b.data(),b.size(),1)!=MZ_OK)throw Error("Não foi possível compactar o estado.");
        compressed.resize(size);b.swap(compressed);meta["compression"]="zlib";
    }
    auto header=meta.dump();std::vector<uint8_t> out={'A','D','V','S','T','A','T','E'};
    uint32_t len=header.size();for(int i=0;i<4;i++)out.push_back((len>>(i*8))&255);
    out.insert(out.end(),header.begin(),header.end());out.insert(out.end(),b.begin(),b.end());store.archive(gameId,store.state(gameId,slot),slot?"Slot "+std::to_string(slot):"Sessão automática");atomicWrite(store.state(gameId,slot),out);
    if(saveAchievements)saveAchievements(store.state(gameId,slot),sha256(out));
    writePng(store.thumbnail(gameId,slot),width,height,pixels);
}
bool Core::hasLegacySlot(int slot)const{
    if(!loaded()||!modern(systemId))return false;
    auto file=autoState(store,*store.find(gameId));
    if(slot){file.replace_extension(""); if(slot>1)file+=std::to_string(slot-1);}
    return fs::is_regular_file(file);
}
void Core::restoreLegacySlot(int slot){
    auto file=autoState(store,*store.find(gameId));
    if(slot){file.replace_extension("");if(slot>1)file+=std::to_string(slot-1);}
    auto old=readLegacyState(file),before=snapshot();
    try{restore(old);}catch(...){restore(before);throw;}
}
void Core::loadState(int slot) {
    if(!fs::is_regular_file(store.state(gameId,slot))&&hasLegacySlot(slot))restoreLegacySlot(slot);
    else loadStateFile(store.state(gameId,slot));
}
void Core::loadStateFile(const fs::path& file) {
    if(!loaded())throw Error("Abra um jogo primeiro.");auto b=readBytes(file,maxState+1024*1024);
    if(b.size()<13 || std::memcmp(b.data(),"ADVSTATE",8))throw Error("Formato de estado inválido.");
    uint32_t n=uint32_t(b[8])|(uint32_t(b[9])<<8)|(uint32_t(b[10])<<16)|(uint32_t(b[11])<<24);
    if(n>4096 || n+12>=b.size())throw Error("Estado incompleto.");
    auto h=json::parse(b.begin()+12,b.begin()+12+n);
    if(h.value("rom",std::string())!=gameId)throw Error("Este estado pertence a outra ROM.");
    if(h.value("core",std::string())!=version||h.value("engine",std::string("mgba"))!=engineId||h.value("system",std::string("gba"))!=systemId)throw Error("Este estado foi criado com outra versão do núcleo. Use o save .sav para migrar.");
    std::vector<uint8_t> body(b.begin()+12+n,b.end());
    if(h.value("compression",std::string())=="zlib"){
        size_t expected=h.value("size",size_t(0));if(!expected||expected>maxState)throw Error("Estado inválido.");
        mz_ulong actual=expected;std::vector<uint8_t> expanded(expected);
        if(mz_uncompress(expanded.data(),&actual,body.data(),body.size())!=MZ_OK||actual!=expected)throw Error("Estado compactado corrompido.");
        body.swap(expanded);
    }
    if(body.size()!=h.value("size",size_t(0)) || mz_crc32(0,body.data(),body.size())!=h.value("crc",mz_ulong(0)))throw Error("Estado corrompido. O jogo atual foi preservado.");
    auto before=snapshot();auto previousDisc=diskIndex();auto wanted=h.value("disc",previousDisc);
    if(wanted!=previousDisc&&wanted>=diskCount())throw Error("O disco deste estado não está no grupo.");
    try{if(wanted!=previousDisc)selectDisk(wanted);restore(body);}catch(...){if(diskIndex()!=previousDisc)selectDisk(previousDisc);restore(before);throw;}
    if(loadAchievements)loadAchievements(file,sha256(b));
}
void Core::applyCheats(const std::vector<Cheat>& codes) {
    if(!loaded())return;if(systemId!="gba"){for(auto& code:codes)if(code.enabled)throw Error("O editor de cheats desta etapa é exclusivo do GBA.");return;}fn_retro_cheat_reset();unsigned index=0;
    // mGBA's libretro adapter ignores the enabled argument: submit only enabled entries.
    for(auto& c:codes){std::string clean;if(c.enabled && validCheat(c.code,clean))fn_retro_cheat_set(index++,true,clean.c_str());}
}
uint32_t Core::readAchievementMemory(uint32_t address,uint8_t* buffer,uint32_t count)const {
    if(!loaded()||!buffer)return 0;
    if(systemId!="gba"){refreshMemory();return rc_libretro_memory_read(&achievementMemory,address,buffer,count);}
    uint32_t read=0;
    for(;read<count;read++){
        uint64_t a=uint64_t(address)+read;uint32_t physical;
        if(a<0x8000)physical=0x03000000+uint32_t(a);
        else if(a<0x48000)physical=0x02000000+uint32_t(a)-0x8000;
        else if(a<0x58000)physical=0x0E000000+uint32_t(a)-0x48000;
        else break;
        bool found=false;
        for(auto& m:memoryMap){if(!m.ptr||!m.len)continue;
            if(m.select && (physical&m.select)!=(m.start&m.select))continue;
            if(physical<m.start)continue;
            auto offset=size_t((physical-m.start)&~m.disconnect);
            if(offset>=m.len)continue;
            buffer[read]=static_cast<const uint8_t*>(m.ptr)[m.offset+offset];found=true;break;
        }
        if(!found)break;
    }
    return read;
}
void Core::getCoreMemory(uint32_t type,rc_libretro_core_memory_info_t* memory){memory->data=static_cast<uint8_t*>(current->fn_retro_get_memory_data(type));memory->size=current->fn_retro_get_memory_size(type);}
void Core::refreshMemory()const{if(!loaded()||!memoryDirty)return;retro_memory_map map{memoryMap.data(),unsigned(memoryMap.size())};rc_libretro_memory_init(&achievementMemory,&map,getCoreMemory,systemInfo(systemId).achievements);memoryDirty=false;}
bool Core::achievementMemoryAvailable()const{if(!loaded())return false;refreshMemory();for(uint32_t i=0;i<achievementMemory.count;i++)if(achievementMemory.data[i]&&achievementMemory.size[i])return true;return false;}
unsigned Core::diskCount()const{return loaded()&&disk.get_num_images?disk.get_num_images():0;}
unsigned Core::diskIndex()const{return loaded()&&disk.get_image_index?disk.get_image_index():0;}
void Core::selectDisk(unsigned index){
    if(index>=diskCount()||!disk.get_image_index||!disk.set_image_index||!disk.set_eject_state)throw Error("Troca de disco indisponível.");
    if(index==diskIndex())return;auto previous=diskIndex();
    if(!disk.set_eject_state(true))throw Error("Não foi possível abrir a bandeja.");
    if(!disk.set_image_index(index)){disk.set_image_index(previous);disk.set_eject_state(false);throw Error("O núcleo recusou o disco.");}
    if(!disk.set_eject_state(false)){disk.set_image_index(previous);disk.set_eject_state(false);throw Error("Não foi possível fechar a bandeja.");}
    samples.clear();memoryDirty=true;
}
void Core::nextDisk(){if(diskCount()<2)throw Error("Este jogo não disponibiliza outro disco.");selectDisk((diskIndex()+1)%diskCount());}

void Core::solar(int level){if(engineId=="mgba"){options["mgba_solar_sensor_level"]=std::to_string(level);variableUpdate=true;}}
bool Core::environment(unsigned cmd,void* data) {
    auto& c=*current;
    switch(cmd) {
        case RETRO_ENVIRONMENT_SHUTDOWN:c.requestedStop=true;return true;
        case RETRO_ENVIRONMENT_SET_MEMORY_MAPS:{auto m=static_cast<retro_memory_map*>(data);if(m->num_descriptors>128)return false;if(m->num_descriptors)c.memoryMap.assign(m->descriptors,m->descriptors+m->num_descriptors);else c.memoryMap.clear();c.memoryDirty=true;return true;}
        case RETRO_ENVIRONMENT_SET_ROTATION:c.rotation=*static_cast<unsigned*>(data)%4;return true;
        case RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE:c.disk=*static_cast<retro_disk_control_callback*>(data);return true;
        case RETRO_ENVIRONMENT_GET_DISK_CONTROL_INTERFACE_VERSION:*static_cast<unsigned*>(data)=0;return true;
        case RETRO_ENVIRONMENT_GET_OVERSCAN:*static_cast<bool*>(data)=false;return true;
        case RETRO_ENVIRONMENT_GET_INPUT_MAX_USERS:*static_cast<unsigned*>(data)=1;return true;
        case RETRO_ENVIRONMENT_GET_CAN_DUPE:*static_cast<bool*>(data)=true;return true;
        case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:{auto f=*static_cast<retro_pixel_format*>(data);if(f>RETRO_PIXEL_FORMAT_RGB565)return false;c.format=f;return true;}
        case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:*static_cast<const char**>(data)=c.systemDirectory.c_str();return true;
        case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:*static_cast<const char**>(data)=c.saveDirectory.c_str();return true;
        case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:static_cast<retro_log_callback*>(data)->log=log;return true;
        case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:*static_cast<unsigned*>(data)=2;return true;
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS:optionDefaults(c.options,static_cast<retro_core_option_definition*>(data));return true;
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_INTL:optionDefaults(c.options,static_cast<retro_core_options_intl*>(data)->us);return true;
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:optionDefaults(c.options,static_cast<retro_core_options_v2*>(data)->definitions);return true;
        case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2_INTL:optionDefaults(c.options,static_cast<retro_core_options_v2_intl*>(data)->us->definitions);return true;
        case RETRO_ENVIRONMENT_GET_VFS_INTERFACE:return provideVfs(static_cast<retro_vfs_interface_info*>(data),c.engineId=="pcsx2"||c.engineId=="ppsspp");
        case RETRO_ENVIRONMENT_SET_CONTENT_INFO_OVERRIDE:return true;
        case RETRO_ENVIRONMENT_GET_GAME_INFO_EXT:*static_cast<const retro_game_info_ext**>(data)=&c.gameExt;return !c.romPath.empty();
        case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER:*static_cast<retro_hw_context_type*>(data)=RETRO_HW_CONTEXT_OPENGL_CORE;return true;
        case RETRO_ENVIRONMENT_SET_HW_SHARED_CONTEXT:return false;
        case RETRO_ENVIRONMENT_SET_HW_RENDER:return c.gl.negotiate(*static_cast<retro_hw_render_callback*>(data));
        case RETRO_ENVIRONMENT_SET_FRAME_TIME_CALLBACK:c.frameTime=*static_cast<retro_frame_time_callback*>(data);return true;
        case RETRO_ENVIRONMENT_GET_JIT_CAPABLE:*static_cast<bool*>(data)=true;return true;
        case RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE:*static_cast<int*>(data)=3;return true;
        case RETRO_ENVIRONMENT_GET_RUMBLE_INTERFACE:static_cast<retro_rumble_interface*>(data)->set_rumble_state=[](unsigned port,retro_rumble_effect e,uint16_t v){return current->rumble && current->rumble(port,e,v);};return true;
        case RETRO_ENVIRONMENT_GET_PERF_INTERFACE:{
            auto& p=*static_cast<retro_perf_callback*>(data);
            p.get_time_usec=nowUsec;p.get_cpu_features=[]()->uint64_t{return (SDL_HasSSE2()?RETRO_SIMD_SSE2:0)|(SDL_HasSSE()?RETRO_SIMD_SSE:0)|(SDL_HasAVX()?RETRO_SIMD_AVX:0)|(SDL_HasAVX2()?RETRO_SIMD_AVX2:0);};
            p.get_perf_counter=[]()->retro_perf_tick_t{return SDL_GetPerformanceCounter();};
            p.perf_register=[](retro_perf_counter* t){t->registered=true;};
            p.perf_start=[](retro_perf_counter* t){t->start=SDL_GetPerformanceCounter();};
            p.perf_stop=[](retro_perf_counter* t){t->total+=SDL_GetPerformanceCounter()-t->start;++t->call_cnt;};
            p.perf_log=[](){};return true;}
        case RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE:{
            auto& ext=*static_cast<retro_disk_control_ext_callback*>(data);
            c.disk={ext.set_eject_state,ext.get_eject_state,ext.get_image_index,ext.set_image_index,ext.get_num_images,ext.replace_image_index,ext.add_image_index};return true;}
        case RETRO_ENVIRONMENT_SET_SUPPORT_ACHIEVEMENTS:return true;
        case RETRO_ENVIRONMENT_SET_VARIABLES:{auto vars=static_cast<const retro_variable*>(data);for(;vars && vars->key;vars++){
            std::string val=vars->value?vars->value:"";auto i=val.find("; ");if(i!=std::string::npos){val=val.substr(i+2);val=val.substr(0,val.find('|'));}
            c.options[vars->key]=val;}return true;}
        case RETRO_ENVIRONMENT_GET_VARIABLE:{auto v=static_cast<retro_variable*>(data);auto special=c.overrides.find(v->key?v->key:"");if(special!=c.overrides.end()){v->value=special->second.c_str();return true;}auto it=c.options.find(v->key?v->key:"");v->value=it==c.options.end()?nullptr:it->second.c_str();return v->value!=nullptr;}
        case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:*static_cast<bool*>(data)=c.variableUpdate;c.variableUpdate=false;return true;
        case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:return true;
        case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:return true;
        case RETRO_ENVIRONMENT_SET_MESSAGE:{auto m=static_cast<const retro_message*>(data);if(m&&m->msg)logCore(m->msg);return true;}
        case RETRO_ENVIRONMENT_GET_MESSAGE_INTERFACE_VERSION:*static_cast<unsigned*>(data)=1;return true;
        case RETRO_ENVIRONMENT_SET_MESSAGE_EXT:{auto m=static_cast<const retro_message_ext*>(data);if(m&&m->msg)logCore(m->msg);return true;}
        case RETRO_ENVIRONMENT_SET_GEOMETRY:{auto g=static_cast<retro_game_geometry*>(data);if(g->aspect_ratio>0)c.aspectRatio=c.rotation%2?1/g->aspect_ratio:g->aspect_ratio;return true;}
        case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:{auto av=static_cast<retro_system_av_info*>(data);if(av->timing.fps>1)c.fps=av->timing.fps;if(av->timing.sample_rate>1000)c.sampleRate=av->timing.sample_rate;if(av->geometry.aspect_ratio>0)c.aspectRatio=c.rotation%2?1/av->geometry.aspect_ratio:av->geometry.aspect_ratio;return true;}
        case RETRO_ENVIRONMENT_GET_LANGUAGE:*static_cast<unsigned*>(data)=RETRO_LANGUAGE_PORTUGUESE_BRAZIL;return true;
        default:return false;
    }
}
void Core::video(const void* data,unsigned w,unsigned h,size_t pitch) {
    auto& c=*current;if(!data || !w || !h || w>4096 || h>4096)return;
    if(data==RETRO_HW_FRAME_BUFFER_VALID){
        // Keep only the latest hardware image when catching up. A later NULL
        // callback duplicates this image, so it must not discard the pending read.
        c.pendingHardwareVideo=true;c.pendingVideoWidth=w;c.pendingVideoHeight=h;
        if(c.captureHardwareVideo)c.presentVideo();
        return;
    }
    c.pendingHardwareVideo=false;
    c.width=w;c.height=h;c.pixels.resize(w*h);auto p=static_cast<const uint8_t*>(data);
    for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++) {
        uint32_t value;
        if(c.format==RETRO_PIXEL_FORMAT_XRGB8888){std::memcpy(&value,p+y*pitch+x*4,4);value|=0xFF000000;}
        else {uint16_t v;std::memcpy(&v,p+y*pitch+x*2,2);unsigned r,g,b;
            if(c.format==RETRO_PIXEL_FORMAT_RGB565){r=(v>>11)&31;g=(v>>5)&63;b=v&31;r=(r<<3)|(r>>2);g=(g<<2)|(g>>4);b=(b<<3)|(b>>2);}
            else{r=(v>>10)&31;g=(v>>5)&31;b=v&31;r=(r<<3)|(r>>2);g=(g<<3)|(g>>2);b=(b<<3)|(b>>2);}
            value=0xFF000000|(r<<16)|(g<<8)|b;}
        c.pixels[y*w+x]=value;
    }
    if(c.rotation){auto source=std::move(c.pixels);bool sideways=c.rotation%2;c.width=sideways?h:w;c.height=sideways?w:h;c.pixels.resize(size_t(w)*h);for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){unsigned dx=x,dy=y;if(c.rotation==1){dx=y;dy=w-1-x;}if(c.rotation==2){dx=w-1-x;dy=h-1-y;}if(c.rotation==3){dx=h-1-y;dy=x;}c.pixels[size_t(dy)*c.width+dx]=source[size_t(y)*w+x];}}
    c.finishFrame();
}
void Core::finishFrame(){
    if(dualScreen()){dualImage=pixels;sourceWidth=width;sourceHeight=height;view.compose(pixels,width,height,wideTop());aspectRatio=float(width)/height;}
    fresh=true;videoFrames++;
}
void Core::updateView(bool toggleSingle){
    if(!loaded()||!dualScreen())return;
    if(toggleSingle)view.single=!view.single;else view.bottomFirst=!view.bottomFirst;
    pointerPressed=false;
    if(!dualImage.empty()){
        pixels=dualImage;width=sourceWidth;height=sourceHeight;
        view.compose(pixels,width,height,wideTop());aspectRatio=float(width)/height;fresh=true;
    }
    auto file=sessionDir(store,*store.find(gameId))/"profile.json";
    auto prefs=readJson(file,json::object());prefs["singleScreen"]=view.single;prefs["bottomFirst"]=view.bottomFirst;
    writeJson(file,prefs);
}
void Core::setScreenLayout(int layout){
    if(!loaded()||!dualScreen())return;view.layout=std::clamp(layout,0,2);pointerPressed=false;
    if(!dualImage.empty()){pixels=dualImage;width=sourceWidth;height=sourceHeight;view.compose(pixels,width,height,wideTop());aspectRatio=float(width)/height;fresh=true;}
    auto file=sessionDir(store,*store.find(gameId))/"profile.json";auto prefs=readJson(file,json::object());prefs["screenLayout"]=view.layout;writeJson(file,prefs);
}
void Core::setPointer(float x,float y,bool pressed){
    pointerPressed=false;
    if(!pressed||!loaded())return;
    if(dualScreen())pointerPressed=view.touch(x,y,wideTop(),pointerX,pointerY);
    else if(x>=0&&x<=1&&y>=0&&y<=1){pointerPressed=true;pointerX=int16_t((2*x-1)*32767);pointerY=int16_t((2*y-1)*32767);}
}
size_t Core::audioBatch(const int16_t* p,size_t frames){auto& c=*current;if(c.engineId=="ppsspp"&&frames)c.pspReady=true;if(c.wantAudio && frames<16384 && c.samples.size()+frames*2<65536)c.samples.insert(c.samples.end(),p,p+frames*2);return frames;}
void Core::audioSample(int16_t l,int16_t r){int16_t p[]={l,r};audioBatch(p,1);}
void Core::poll(){}
int16_t Core::input(unsigned port,unsigned device,unsigned index,unsigned id) {
    if(port)return 0;
    auto& c=*current;
    switch(device&RETRO_DEVICE_MASK){
    case RETRO_DEVICE_JOYPAD:
        if(c.wideTop() && id==RETRO_DEVICE_ID_JOYPAD_L3)return 0; // Screen ordering belongs to the frontend.
        return id==RETRO_DEVICE_ID_JOYPAD_MASK?static_cast<int16_t>(c.wideTop()?c.buttons&~(1u<<14):c.buttons):id<16?((c.buttons>>id)&1):0;
    case RETRO_DEVICE_ANALOG:
        if(index<2&&id<2)return c.analog[index*2+id];
        if(index==RETRO_DEVICE_INDEX_ANALOG_BUTTON&&id<16)return (c.buttons&(1u<<id))?32767:0;
        return 0;
    case RETRO_DEVICE_POINTER:
        if(index!=0)return 0;
        if(id==RETRO_DEVICE_ID_POINTER_PRESSED||id==RETRO_DEVICE_ID_POINTER_COUNT)return c.pointerPressed;
        if(id==RETRO_DEVICE_ID_POINTER_X)return c.pointerX;
        if(id==RETRO_DEVICE_ID_POINTER_Y)return c.pointerY;
        return 0;
    default:return 0;
    }
}
void Core::log(enum retro_log_level level,const char* format,...){
    if(!format||level<RETRO_LOG_INFO)return;
    char line[2048]{};va_list args;va_start(args,format);std::vsnprintf(line,sizeof(line),format,args);va_end(args);
    logCore(line);if(level>=RETRO_LOG_WARN)std::fputs(line,stderr);
}
bool writePng(const fs::path& p,unsigned w,unsigned h,const std::vector<uint32_t>& argb) {
    if(argb.size()!=w*h)return false;std::vector<uint8_t> rgba(w*h*4);
    for(size_t i=0;i<argb.size();i++){auto v=argb[i];rgba[i*4]=(v>>16)&255;rgba[i*4+1]=(v>>8)&255;rgba[i*4+2]=v&255;rgba[i*4+3]=255;}
    int n=0;auto bytes=stbi_write_png_to_mem(rgba.data(),w*4,w,h,4,&n);if(!bytes)return false;
    try{atomicWrite(p,{bytes,bytes+n},false);}catch(...){STBIW_FREE(bytes);throw;}
    STBIW_FREE(bytes);return true;
}
}
