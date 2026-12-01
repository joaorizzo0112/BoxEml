#pragma once
#include "core.hpp"
#include "pad.hpp"
#include "engine.hpp"
#include "achievements.hpp"
#include "library_tools.hpp"
#include <deque>
#include <functional>
#include <memory>
#include <future>
#include "experience.hpp"
#include "backup.hpp"
#include "imgui/imgui.h"

namespace ad {
class App {
public:
    App(Store& store,Core& core,SDL_Window* window,SDL_Renderer* renderer,const fs::path& base);
    ~App();
    void event(const SDL_Event& e);
    void prepareNavigation();
    void update(double dt);
    void recordPresentation(double renderMs);
    void draw();
    void start(const std::string& id);
    void showRecovery();
    void importInitial(const fs::path&,const std::string&);
    void stop();
    void shutdown();
    void notify(const std::string& message,bool error=false);
    void presentAchievement(const AchievementNotice& notice);
    int page=1;
    bool paused=false,fullscreen=false,quit=false;
private:
    Store& store;Core& core;SDL_Window* window;SDL_Renderer* renderer;fs::path base;
    std::unique_ptr<Achievements> achievements;
    AchievementNotices achievementNotices;
    std::map<std::string,CarouselMotion> carousels;
    bool reduceMotion=false;
    double motionPreferenceClock=0;
    ImFont *noticeLabelFont=nullptr,*noticeTitleFont=nullptr,*noticeDescriptionFont=nullptr;
    void cardCarousel(const std::string& id,float width,float height,SDL_Texture* cover);
    void drawAchievementNotice();
    void refreshMotionPreference();
    FolderImport folderImport;
    bool folderCompletionShown=true,galleryDirty=true,colorDraftActive=false;
    std::string galleryFilter;
    fs::path selectedShot;
    std::vector<Shot> galleryShots;
    int remapShortcut=-1;
    std::string librarySystem;
    const char* controlLabel(size_t index) const;
    int controlCount()const{return core.loaded()&&(core.systemId=="snes"||core.systemId=="sega32x"||modern(core.systemId))?12:10;}
    void systemsPanel();
    ColorTuning colorDraft,textureColors,previewColors;
    SDL_Texture* colorPreviewTexture=nullptr;
    uint64_t previewFrame=UINT64_MAX;
    int previewFilter=-1,previewStrength=-1;
    unsigned previewWidth=0,previewHeight=0;
    void openFolderPicker();void importFolder(const fs::path&);
    void folderPanel();void gallery();void openGallery(std::string gameId="");void statisticsPanel();
    void shortcutSettings();void gamepadMonitor();void colorSettings();void updateColorPreview();
    bool shortcutHeld(ShortcutAction)const;std::string shortcutLabel(ShortcutAction)const;
    void dispatchShortcut(ShortcutAction);void openFolderDialog(const std::string&,std::function<void(const fs::path&)>);
    std::string managingId;
    char editTitle[512]{},raUser[128]{},raPassword[256]{},raWebKey[256]{};
    bool raRemember=false;
    int padWizard=-1;std::array<int,12> wizardButtons{};
    double performanceClock=0,emulatedFps=0;uint64_t performanceFrames=0;
    uint64_t presentationStamp=0,presentationFrames=0,presentedImages=0;
    double presentationClock=0,presentationCost=0,imageFps=0,uiRenderMs=0;
    bool imageUploaded=false;
    void continueGame(const std::string& id);void manageGame(const std::string& id);
    void setLocalCover(const std::string& id,const fs::path& file);void invalidateImage(const fs::path&);
    void gameDetails();void historyPanel();void accountPanel();void gamepadWizard();void performanceOverlay();
    void graphicsPanel(const Game& game);void graphicsSettings();
    std::string graphicsGameId;
    Settings graphicsDraft;
    bool graphicsDirty=false;
    SDL_Texture* graphicsPreviewTexture=nullptr;
    uint64_t graphicsPreviewFrame=UINT64_MAX;
    int graphicsPreviewFilter=-1,graphicsPreviewStrength=-1;
    ColorTuning graphicsPreviewColors;
    void updateGraphicsPreview();
    ExperiencePreferences experience;
    int experienceTab=-1;
    FrameHistory frameHistory;
    QualityMeasurement quality;
    bool vsyncApplied=false;
    BackupProgress backupProgress;
    std::future<BackupResult> backupJob;
    void experiencePanel();void screenLayouts(const Game&);void discGroup(const Game&);
    void setVsync(bool);void saveExperience();void beginBackup(const fs::path&,bool);void pollBackup();void backupScreen();
    void screenEffect(ImDrawList*,ImVec2,ImVec2,const Settings* draft=nullptr);
    void sampleCore(double milliseconds);
    SDL_Texture* frameTexture=nullptr;
    SDL_Texture* originalTexture=nullptr;
    unsigned textureWidth=0,textureHeight=0;
    bool originalPreviewDirty=true;
    int textureFilter=-1,textureStrength=-1;
    SDL_AudioDeviceID audio=0;int audioRate=0;
    SDL_GameController* controller=nullptr;SDL_Joystick* raw=nullptr;
    Pad pad;PadState padState;Chords chords=initialChords(false);int captureAction=-1;Buttons captured=0;bool editPad=false,captureArmed=false;
    SDL_Joystick* joystick()const;Buttons readPad()const;void padInput(Buttons);void padEvent(const SDL_Event&);void padPanel();void padDrawing(float,float);void bindPad(int,Buttons);
    std::string pending;
    bool resumePending=false, restoreAfterBoot=false, protectAuto=false;
    void restoreAuto();
    void openGame(const std::string&,bool resume);
    std::string recoveryId,recoveryText;
    void recoveryDialog();
    void enginePanel();void discDialog();
    fs::path discSource;
    std::string discGame,launchId;
    bool launchPainted=false;
    bool discWii=false,discPlay=false,launchResume=false;
    unsigned launchStep=0;
    void advanceLaunch();void drawLaunch();void cancelLaunch();
    uint16_t rumbleMotors[2]{};
    ImFont *font=nullptr,*heading=nullptr,*large=nullptr;
    double accumulator=0,saveClock=0,session=0,noticeTime=0,uiFps=0;
    int libFilter=0,remap=-1,remapPad=-1;
    bool focus=true,turboA=false,turboB=false,focusPause=false,wasRewinding=false,needDialog=false,fastForward=false,closePanel=false;
    std::array<bool,SDL_NUM_SCANCODES> keyDown{};
    std::string notice,confirmLabel;
    bool noticeError=false;
    std::function<void()> confirmation;
    char search[160]{},cheatName[100]{},cheatCode[2048]{};
    std::vector<Cheat> cheatList;
    std::deque<std::vector<uint8_t>> rewind;
    size_t rewindBytes=0;
    uint64_t screenshotCounter=0;
    int dialogMode=0;
    bool cancelPopup=false;
    fs::path dialogDir;
    char dialogPath[2048]{},dialogName[300]{};
    std::function<void(const fs::path&)> dialogAction;
    std::map<std::string,SDL_Texture*> thumbnails;
    void library();void player();void states();void controls();void settings();void about();
    void menus();void footer();void panels();void cheats();void dialogs();
    void recentGames();void openRomPicker();void playDemo();void toggleFullscreen();
    void setVideoMode(int mode);void setGameSize(int width);void videoSettings();
    void toast();
    void fileDialog(const std::string& title,int mode,std::function<void(const fs::path&)> action,std::string defaultName="");
    std::string dialogTitle;
    void ask(const std::string& text,std::function<void()> action);
    void guarded(const std::function<void()>& action);
    void import(const fs::path& p);
    void saveSlot(int n);void loadSlot(int n);
    void resetRewind();void screenshot();void openData();void openController();void openAudio();
    uint16_t input();
    void drawScreen(ImVec2 size);
    SDL_Texture* thumbnail(const fs::path& p);
};

}
