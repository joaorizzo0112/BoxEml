#include "engine.hpp"
#include "firmware.hpp"
#include <algorithm>
#include <fstream>
#include <cstring>
namespace ad {
fs::path bundledCore(const fs::path& base,const std::string& system){
#ifdef _WIN32
    constexpr auto extension=".dll";
#else
    constexpr auto extension=".so";
#endif
    return base/"cores"/(std::string(systemInfo(system).core)+"_libretro"+extension);
}
int wiiProfile(const Store& store,const Game& game){
    auto prefs=readJson(sessionDir(store,game)/"profile.json",json::object());
    if(prefs.contains("wii"))return std::clamp(prefs.value("wii",0),0,2);
    std::ifstream f(store.rom(game.id),std::ios::binary);unsigned char header[16]{};
    if(!f.read(reinterpret_cast<char*>(header),16))return 0;
    if(!std::memcmp(header,"RVZ\1",4))f.seekg(0x58);
    else if(!std::memcmp(header,"WBFS",4)&&header[8]>=9&&header[8]<=16)f.seekg(1u<<header[8]);
    else f.seekg(0);
    char id[6];if(f.read(id,6)&&!std::memcmp(id,"SMN",3)&&id[4]=='0'&&id[5]=='1')return 2;
    return 0;
}
unsigned wiiDevice(const Store& store,const Game& game){
    const unsigned devices[]={769,1025,513};return devices[wiiProfile(store,game)];
}
fs::path sessionDir(const Store &s, const Game &g) { return s.root / "engine-games" / g.id; }
fs::path autoState(const Store &s, const Game &g) {
    return sessionDir(s, g) / "states" / (utf8(path(g.source).stem()) + ".state.auto");
}
fs::path autoPreview(const Store &s, const Game &g) {
    auto p = autoState(s, g);
    p += ".png";
    return p;
}
std::string needsFirmware(const Store &s, const Game &g) {
    if(g.system=="ps2"&&!configuredPart(s,Part::Ps2).valid)
        return "O PS2 precisa de uma BIOS com ROMVER válido. Abra Sistemas e BIOS e selecione sua cópia.";
    if(useDsiMode(s,g)){
        std::string missing;
        for(const auto& row:partSpecs()){
            if(row.id!=Part::Arm7i&&row.id!=Part::Arm9i&&row.id!=Part::DsiFw&&row.id!=Part::Nand)continue;
            if(!configuredPart(s,row.id).valid){if(!missing.empty())missing+=", ";missing+=row.name;}
        }
        if(!missing.empty())return "Para abrir este jogo em modo DSi, configure "+missing+".";
    }
    return {};
}
}
