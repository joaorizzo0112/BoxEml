#pragma once
#include "core.hpp"
#include "network.hpp"
#include "presentation.hpp"
#include "rcheevos/include/rc_client.h"
#include <set>
namespace ad {
std::string achievementMediaHash(const Store&,const Game&);
std::string gbaAchievementHash(const std::vector<uint8_t>& rom);
std::string achievementHash(const std::vector<uint8_t>& rom,const std::string& system);
std::string compatibilityLabel(const Game& game);
std::string compatibilityExplanation(const Game& game);
struct AchievementRow {std::string title,description,progress;unsigned points=0;bool unlocked=false,unsupported=false;};
class Achievements {
public:
    Achievements(Store&,Core&,HttpTransport transport=httpsRequest);
    ~Achievements();
    void login(const std::string& user,const std::string& password,bool remember);
    void logout();
    void resumeLogin();
    void poll();void frame();void reset();
    void start(const std::string& id);void stop();void blockCheats();
    void scanLibrary();void scan(const std::string& id);
    void setWebKey(std::string key);
    std::vector<AchievementRow> list()const;
    std::function<void(const std::string&,bool)> notify;
    std::function<void(const fs::path&)> imageChanged;
    std::function<void(const AchievementNotice&)> unlockedNotice;
    std::string accountMessage="Entre na sua conta para ativar conquistas.",runtimeMessage;
    bool loggingIn=false,remembered=false,blocked=false;
    bool connected()const{return rc_client_get_user_info(client)!=nullptr;}
    std::string username()const;
    bool scanning()const{return scanBusy||!scanIds.empty();}
    unsigned unlockedEvents=0;
    bool hasWebKey()const{return !webKey.empty();}
    void saveProgress(const fs::path&,const std::string&);
    void loadProgress(const fs::path&,const std::string&);
private:
    Store& store;Core& core;HttpQueue http;rc_client_t* client=nullptr;
    std::string webKey,currentId;bool closing=false,scanBusy=false,remember=false;
    uint64_t epoch=0;std::deque<std::string> scanIds;std::set<std::string> queued;
    fs::path pendingProgress;std::string pendingHash;
    void nextScan();void persist();
    void fetchArt(const std::string& id,unsigned gameId,const std::string& icon,uint64_t generation);
    void download(const std::string&,const fs::path&,uint64_t generation);
    static uint32_t readMemory(uint32_t,uint8_t*,uint32_t,rc_client_t*);
    static void serverCall(const rc_api_request_t*,rc_client_server_callback_t,void*,rc_client_t*);
    static void loginDone(int,const char*,rc_client_t*,void*);
    static void gameDone(int,const char*,rc_client_t*,void*);
    static void event(const rc_client_event_t*,rc_client_t*);
};
}
