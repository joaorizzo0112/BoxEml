#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
#include "json.hpp"
#include "input_settings.hpp"
#include "colors.hpp"
#include "graphics.hpp"
#include "systems.hpp"

namespace ad {
namespace fs = std::filesystem;
using json = nlohmann::json;
struct Error : std::runtime_error { using std::runtime_error::runtime_error; };
std::string utf8(const fs::path& p);
fs::path path(const std::string& s);
std::vector<uint8_t> readBytes(const fs::path& p, size_t maximum=64*1024*1024);
void atomicWrite(const fs::path& p, const std::vector<uint8_t>& bytes, bool backup=true);
void writeJson(const fs::path& p, const json& value);
json readJson(const fs::path& p, json fallback);
std::string sha256(const std::vector<uint8_t>& bytes);
std::string timestamp();
bool validCoverImage(const std::vector<uint8_t>& data);
std::string duration(double seconds);

struct Game {
    std::string id, title, code;
    bool favorite=false;
    double seconds=0;
    int64_t lastPlayed=0;
    std::string raHash;
    unsigned raId=0, raAchievements=0;
    int raStatus=0; // 0 unchecked, 1 supported, 2 unknown hash, 3 no achievements, 4 network error
    int64_t raChecked=0;
    std::string system="gba",contentHash,source;
    std::vector<std::string> discs;
};
void to_json(json& j, const Game& g);
void from_json(const json& j, Game& g);
struct Cheat { std::string name, code; bool enabled=true; };
void to_json(json& j, const Cheat& c);
void from_json(const json& j, Cheat& c);
struct Settings {
    int volume=70, speed=2, filter=0, slot=1, solar=0;
    int videoMode=0, smoothing=70, windowImageWidth=0;
    int screenEffect=0,effectStrength=35;
    int deadZone=12000;
    ColorTuning colors;
    GraphicsOptions graphics;
    bool showPerformance=false, efficientPresentation=true;
    bool integerScale=false, rewind=true, pauseUnfocused=true, autoResume=false;
    // libretro joypad IDs: B, Select, Start, Up, Down, Left, Right, A, L, R.
    std::array<int,12> keys={29,229,40,82,81,80,79,27,4,22,6,25};
    std::array<int,12> padButtons={1,4,6,11,12,13,14,0,9,10,2,3};
};
struct Shot {fs::path file;std::string gameId,title,date;};
struct HistoryEntry { fs::path file; std::string label, date; bool state=false; };
class Store {
public:
    fs::path root, gamesDir, savesDir, statesDir, shotsDir, systemDir;
    std::vector<Game> games;
    Settings settings;
    std::array<Hotkey,shortcutCount> hotkeys=defaultHotkeys();
    std::string warning;
    explicit Store(const fs::path& directory);
    Settings settingsForGame(const std::string& id) const;
    void saveGameGraphics(const std::string& id,const Settings& draft);
    void save();
    void setHotkey(ShortcutAction action,Hotkey hotkey);
    void resetHotkeys();
    bool reservedGameKey(int key) const;
    void beginSession(const std::string& id,int64_t now=0);
    void recordPlay(const std::string& id,double seconds,int64_t now=0);
    void endSession(int64_t now=0);
    const json& statistics() const{return statisticsDb;}
    void registerShot(const fs::path& file,const std::string& id);
    std::vector<Shot> screenshots() const;
    void deleteShot(const fs::path& file);
    void exportShot(const fs::path& source,const fs::path& destination) const;
    void beginProfile(const std::string& id);
    void endProfile();
    bool hasProfile(const std::string& id) const;
    void archive(const std::string& id,const fs::path& file,const std::string& label);
    std::vector<HistoryEntry> history(const std::string& id) const;
    fs::path cover(const std::string& id) const;
    fs::path remoteCover(const std::string& id) const;
    fs::path gameIcon(const std::string& id) const;
    std::string profileId;
    void setGameSystem(Game&,const std::string&);
    std::vector<std::string> importFile(const fs::path& source,const std::string& selectedSystem="");
    std::string importRom(const std::vector<uint8_t>& data, std::string title,const std::string& system="gba");
    Game* find(const std::string& id);
    fs::path rom(const std::string& id) const;
    fs::path sav(const std::string& id) const;
    fs::path state(const std::string& id, int slot) const;
    fs::path thumbnail(const std::string& id, int slot) const;
    std::vector<Cheat> cheats(const std::string& id) const;
    void saveCheats(const std::string& id, const std::vector<Cheat>& cheats);
private:
    Settings defaults;
    json statisticsDb;
    std::string activeSessionId;
};
std::string calendarDay(int64_t seconds);
bool validCheat(const std::string& input, std::string& normalized);
}
