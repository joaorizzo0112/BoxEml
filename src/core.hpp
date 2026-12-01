#pragma once
#include "storage.hpp"
#include "gl_video.hpp"
#include "dual_screen.hpp"
#include "libretro.h"
#include <SDL.h>
#include <map>
#include <atomic>
#include <functional>
#include "rcheevos/src/rc_libretro.h"

namespace ad {
class Core {
public:
    Core(Store& store, const fs::path& directory);
    ~Core();
    void load(const std::string& id,bool softwareVideo=false);
    void unload();
    void run(uint16_t buttons, bool audio=true, bool captureVideo=true);
    void presentVideo();
    uint64_t videoReadbacks=0;
    double videoReadbackMs=0;
    void reset();
    bool dualScreen() const { return systemId=="nds"||systemId=="dsi"||systemId=="3ds"||systemId=="n3ds"; }
    bool wideTop() const { return systemId=="3ds"||systemId=="n3ds"; }
    DualScreenView view;
    std::array<int16_t,4> analog{};
    int16_t pointerX=0,pointerY=0;
    bool pointerPressed=false;
    void updateView(bool toggleSingle);
    void setPointer(float x,float y,bool pressed);
    bool supportsStates() const { return !dsiMode; }
    bool readyForStates() const { return systemId!="psp"||pspReady.load(); }
    bool canRewind() const;
    std::atomic<bool> requestedStop{false};
    void restoreLegacySlot(int slot);
    bool hasLegacySlot(int slot) const;
    uint64_t videoFrames=0;
    std::function<bool(unsigned,unsigned,uint16_t)> rumble;
    void flushSave();
    void importSave(const fs::path& file);
    void saveState(int slot);
    void loadState(int slot);
    void loadStateFile(const fs::path& file);
    uint32_t readAchievementMemory(uint32_t address,uint8_t* buffer,uint32_t count) const;
    std::function<void()> resetAchievements;
    std::function<void(const fs::path&,const std::string&)> saveAchievements,loadAchievements;
    std::vector<uint8_t> snapshot();
    void restore(const std::vector<uint8_t>& bytes);
    void applyCheats(const std::vector<Cheat>& codes);
    bool loaded()const{return !gameId.empty();}
    void solar(int level);
    bool achievementMemoryAvailable()const;
    unsigned diskCount()const;unsigned diskIndex()const;void selectDisk(unsigned);void nextDisk();
    void setScreenLayout(int);int screenLayout()const{return view.layout;}
    std::string gameId, name, version,systemId="gba",engineId="mgba";
    std::map<std::string,std::string> appliedGraphics;
    float aspectRatio=1.5f;
    std::vector<uint32_t> pixels;
    std::vector<int16_t> samples;
    unsigned width=240,height=160;
    double fps=59.727500569606,sampleRate=32768;
    uint64_t frame=0;
    bool fresh=false;
private:
    Store& store;
    fs::path coreDirectory;
    void openCore(const std::string& id);void closeCore();void unloadContent();
    GlVideo gl;
    retro_frame_time_callback frameTime{};
    retro_game_info_ext gameExt{};
    std::string contentDir, contentName, contentExt;
    std::map<std::string,std::string> overrides;
    void configure(const Game&,bool softwareVideo);
    void finishFrame();
    std::vector<uint32_t> dualImage;
    unsigned sourceWidth=0,sourceHeight=0;
    unsigned rotation=0;
    retro_disk_control_callback disk{};
    mutable rc_libretro_memory_regions_t achievementMemory{};
    mutable bool memoryDirty=true;
    void refreshMemory()const;
    static void getCoreMemory(uint32_t,rc_libretro_core_memory_info_t*);
    void* handle=nullptr;
    bool dsiMode=false;
    std::atomic<bool> pspReady{false};
    bool captureHardwareVideo=true,pendingHardwareVideo=false;
    unsigned pendingVideoWidth=0,pendingVideoHeight=0;
    bool initialized=false, wantAudio=true, variableUpdate=false, needFullPath=false;
    uint16_t buttons=0;
    retro_pixel_format format=RETRO_PIXEL_FORMAT_0RGB1555;
    std::map<std::string,std::string> options;
    std::string systemDirectory,saveDirectory,romPath;
    std::vector<uint8_t> romData;
    std::vector<retro_memory_descriptor> memoryMap;
    static Core* current;
    static bool environment(unsigned cmd,void* data);
    static void video(const void*,unsigned,unsigned,size_t);
    static size_t audioBatch(const int16_t*,size_t);
    static void audioSample(int16_t,int16_t);
    static void poll();
    static int16_t input(unsigned,unsigned,unsigned,unsigned);
    static void log(enum retro_log_level,const char*,...);
#define AD_RETRO_FUNCTIONS(X) \
 X(retro_init) X(retro_deinit) X(retro_api_version) X(retro_get_system_info) X(retro_get_system_av_info) \
 X(retro_set_environment) X(retro_set_video_refresh) X(retro_set_audio_sample) X(retro_set_audio_sample_batch) \
 X(retro_set_input_poll) X(retro_set_input_state) X(retro_set_controller_port_device) \
 X(retro_load_game) X(retro_unload_game) X(retro_run) X(retro_reset) X(retro_serialize_size) \
 X(retro_serialize) X(retro_unserialize) X(retro_get_memory_data) X(retro_get_memory_size) X(retro_cheat_reset) X(retro_cheat_set)
#define AD_DECLARE(name) decltype(&::name) fn_##name=nullptr;
    AD_RETRO_FUNCTIONS(AD_DECLARE)
#undef AD_DECLARE
};
bool writePng(const fs::path& path, unsigned w,unsigned h,const std::vector<uint32_t>& argb);
}
