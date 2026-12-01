#include "systems.hpp"
#include "media.hpp"
#include "storage.hpp"
#include "rcheevos/include/rc_consoles.h"
#include <algorithm>
#include <cctype>
#include <cstring>
namespace ad {
namespace {
std::string lower(std::string s){std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return std::tolower(c);});return s;}
bool signature(const std::vector<uint8_t>& b,size_t at,const char* text,size_t n){return at<=b.size()&&n<=b.size()-at&&!std::memcmp(b.data()+at,text,n);}
std::string extensionSystem(const std::string& e){
    if(e==".gb")return "gb";if(e==".gbc")return "gbc";if(e==".gba")return "gba";
    if(e==".nes"||e==".unf"||e==".unif")return "nes";if(e==".fds")return "fds";
    if(e==".sfc"||e==".smc")return "snes";if(e==".sms")return "mastersystem";if(e==".gg")return "gamegear";
    if(e==".sg"||e==".sg1000")return "sg-1000";if(e==".a26")return "atari2600";if(e==".a78")return "atari7800";
    if(e==".lnx")return "atarilynx";if(e==".ngp")return "ngp";if(e==".ngc"||e==".ngpc")return "ngpc";
    if(e==".32x")return "sega32x";if(e==".pce")return "pcengine";return "";
}
}
const std::vector<System>& systems(){static const std::vector<System> list={
    {"gba","Game Boy Advance","GBA","gba","mgba",RC_CONSOLE_GAMEBOY_ADVANCE,240,160,1.5f,"",0},
    {"gb","Game Boy","GB","gb","mgba",RC_CONSOLE_GAMEBOY,160,144,160.f/144,"",0},
    {"gbc","Game Boy Color","GBC","gbc","mgba",RC_CONSOLE_GAMEBOY_COLOR,160,144,160.f/144,"",0},
    {"nes","Nintendo Entertainment System","NES","nes","fceumm",RC_CONSOLE_NINTENDO,256,240,4.f/3,"",0},
    {"fds","Famicom Disk System","FDS","fds","fceumm",RC_CONSOLE_NINTENDO,256,240,4.f/3,"disksys.rom",8192},
    {"snes","Super Nintendo","SNES","sfc","snes9x",RC_CONSOLE_SUPER_NINTENDO,256,224,4.f/3,"",0},
    {"mastersystem","Sega Master System","Master System","sms","gearsystem",RC_CONSOLE_MASTER_SYSTEM,256,192,4.f/3,"",0},
    {"gamegear","Sega Game Gear","Game Gear","gg","gearsystem",RC_CONSOLE_GAME_GEAR,160,144,160.f/144,"",0},
    {"sg-1000","Sega SG-1000","SG-1000","sg","gearsystem",RC_CONSOLE_SG1000,256,192,4.f/3,"",0},
    {"atari2600","Atari 2600","Atari 2600","a26","stella2014",RC_CONSOLE_ATARI_2600,160,192,4.f/3,"",0},
    {"atari7800","Atari 7800","Atari 7800","a78","prosystem",RC_CONSOLE_ATARI_7800,320,240,4.f/3,"",0},
    {"atarilynx","Atari Lynx","Lynx","lnx","handy",RC_CONSOLE_ATARI_LYNX,160,102,160.f/102,"lynxboot.img",512},
    {"ngp","Neo Geo Pocket","Neo Geo Pocket","ngp","mednafen_ngp",RC_CONSOLE_NEOGEO_POCKET,160,152,160.f/152,"",0},
    {"ngpc","Neo Geo Pocket Color","NG Pocket Color","ngc","mednafen_ngp",RC_CONSOLE_NEOGEO_POCKET,160,152,160.f/152,"",0},
    {"sega32x","Sega 32X","32X","32x","picodrive",RC_CONSOLE_SEGA_32X,320,224,4.f/3,"",0},
    {"pcengine","PC Engine / TurboGrafx-16","PC Engine","pce","mednafen_pce_fast",RC_CONSOLE_PC_ENGINE,256,240,4.f/3,"",0},
    {"n64","Nintendo 64","N64","z64","mupen64plus_next",RC_CONSOLE_NINTENDO_64,320,240,4.f/3,"",0},
    {"ps1","PlayStation","PS1","cue","pcsx_rearmed",RC_CONSOLE_PLAYSTATION,320,240,4.f/3,"",0},
    {"ps2","PlayStation 2","PS2","iso","pcsx2",RC_CONSOLE_PLAYSTATION_2,640,448,4.f/3,"",0},
    {"psp","PlayStation Portable","PSP","iso","ppsspp",RC_CONSOLE_PSP,480,272,480.f/272,"",0},
    {"wii","Nintendo Wii","Wii","rvz","dolphin",RC_CONSOLE_WII,640,480,4.f/3,"",0},
    {"nds","Nintendo DS","DS","nds","melondsds",RC_CONSOLE_NINTENDO_DS,256,384,2.f/3,"",0},
    {"dsi","Nintendo DSi","DSi","nds","melondsds",RC_CONSOLE_NINTENDO_DSI,256,384,2.f/3,"",0},
    {"3ds","Nintendo 3DS / 2DS","3DS / 2DS","3ds","citra",RC_CONSOLE_NINTENDO_3DS,400,480,5.f/6,"",0},
    {"n3ds","New Nintendo 3DS / New 2DS XL","New 3DS","3ds","citra",RC_CONSOLE_NINTENDO_3DS,400,480,5.f/6,"",0}
};return list;}
const System& systemInfo(const std::string& id){for(auto& s:systems())if(id==s.id)return s;throw Error("Console ainda não integrado nesta etapa: "+id);}
std::string systemFolderHint(const std::filesystem::path& file){
    auto folder=file.parent_path();for(int n=0;n<12&&!folder.empty();n++,folder=folder.parent_path()){
        auto name=lower(folder.filename().u8string());for(auto& s:systems())if(name==s.id)return s.id;
        if(name=="playstation"||name=="playstation 1"||name=="psx")return "ps1";if(name=="playstation 2")return "ps2";if(name=="nintendo wii")return "wii";if(name=="nintendo dsi")return "dsi";if(name=="ds")return "nds";if(name=="2ds")return "3ds";if(name=="new 3ds"||name=="new 2ds xl")return "n3ds";if(name=="32x")return "sega32x";
        if(name=="playstation portable"||name=="sony psp")return "psp";
        if(name=="sms"||name=="master system")return "mastersystem";if(name=="sg1000")return "sg-1000";
        if(name=="gg")return "gamegear";if(name=="lynx")return "atarilynx";
        if(folder==folder.parent_path())break;
    }return "";
}
bool romCandidate(const std::filesystem::path& file){auto ext=lower(file.extension().u8string());auto hint=systemFolderHint(file);
    if(ext==".bin"&&opticalBin(file,hint)){
        auto cue=file;cue.replace_extension(".cue");
        if(fs::is_regular_file(cue))return false;
        return true;
    }
    return (modernFile(file)&&ext!=".exe")||ext==".zip"||!extensionSystem(ext).empty()||((ext==".bin"||ext==".rom")&&!hint.empty()&&!modern(hint));}
std::string detectSystem(const std::vector<uint8_t>& b,const std::filesystem::path& source,const std::string& selected){
    auto ext=lower(source.extension().u8string());auto id=selected.empty()?extensionSystem(ext):selected;
    if(selected.empty()){
        if(signature(b,0x100,"SEGA 32X",8))id="sega32x";
        else if(signature(b,0,"NES\x1a",4)||signature(b,0,"UNIF",4))id="nes";
        else if(signature(b,0,"FDS\x1a",4))id="fds";
        else if(signature(b,0,"LYNX",4))id="atarilynx";
        else if(signature(b,1,"ATARI7800",9))id="atari7800";
        else if(b.size()>=0x150&&signature(b,0x104,"\xce\xed\x66\x66",4))id=(b[0x143]&0x80)?"gbc":"gb";
        if((ext==".ngp"||ext==".ngc"||ext==".ngpc")&&b.size()>=64)id=(b[0x23]&0x10)?"ngpc":"ngp";
        if(id.empty()&&(ext==".bin"||ext==".rom"))id=systemFolderHint(source);
    }
    if(id.empty())throw Error("Console não identificado. Para arquivos .bin/.rom, selecione o console no filtro da biblioteca ou use uma pasta com o nome do sistema.");
    validateRom(b,id);return id;
}
void validateRom(const std::vector<uint8_t>& b,const std::string& id){
    systemInfo(id);if(b.empty()||b.size()>64*1024*1024)throw Error("Tamanho de ROM inválido.");bool ok=false;
    if(id=="gba")ok=b.size()>=192&&b.size()<=32*1024*1024&&b[0xB2]==0x96;
    else if(id=="gb"||id=="gbc")ok=b.size()>=0x150&&b.size()<=8*1024*1024&&signature(b,0x104,"\xce\xed\x66\x66",4);
    else if(id=="nes"){
        if(signature(b,0,"UNIF",4))ok=b.size()>=32;
        else if(b.size()>=16&&signature(b,0,"NES\x1a",4)){
            size_t required=16+((b[6]&4)?512:0)+size_t(b[4])*16384+size_t(b[5])*8192;
            ok=b[4]>0&&required<=b.size();
        }
    }else if(id=="fds"){size_t offset=signature(b,0,"FDS\x1a",4)?16:0;ok=b.size()>=offset+65500&&(b.size()-offset)%65500==0;}
    else if(id=="snes"){
        size_t offset=b.size()%32768==512?512:0;
        for(size_t base:{size_t(0x7FC0),size_t(0xFFC0),size_t(0x40FFC0)})if(b.size()>=offset+base+64){auto mode=b[offset+base+0x15]&15;auto reset=b[offset+base+0x3C]|unsigned(b[offset+base+0x3D])<<8;if(mode<=5&&reset>=0x8000)ok=true;}
    }else if(id=="mastersystem"||id=="gamegear"||id=="sg-1000")ok=b.size()>=1024&&b.size()<=8*1024*1024&&(b.size()%1024==0||b.size()%1024==512);
    else if(id=="atari2600")ok=b.size()>=2048&&b.size()<=512*1024&&b.size()%1024==0;
    else if(id=="atari7800")ok=b.size()>=4096&&b.size()<=1024*1024&&(signature(b,1,"ATARI7800",9)||b.size()%1024==0);
    else if(id=="atarilynx")ok=b.size()>64&&signature(b,0,"LYNX",4);
    else if(id=="ngp"||id=="ngpc")ok=b.size()>=64&&b.size()<=8*1024*1024;
    else if(id=="sega32x")ok=b.size()>=0x400&&signature(b,0x100,"SEGA",4)&&(signature(b,0x100,"SEGA 32X",8)||signature(b,0x3C0,"MARS",4));
    else if(id=="pcengine")ok=b.size()>=8192&&b.size()<=8*1024*1024&&(b.size()%8192==0||b.size()%8192==512);
    if(!ok)throw Error("ROM inválida para "+std::string(systemInfo(id).name)+" (cabeçalho ou tamanho).");
}
std::string romExtensions(){return ".gba .gb .gbc .nes .unf .unif .fds .sfc .smc .sms .gg .sg .a26 .a78 .lnx .ngp .ngc .ngpc .pce .32x .zip .n64 .v64 .z64 .cue .bin .img .iso .chd .m3u .elf .exe .pbp .prx .cso .wbfs .rvz .dol .nds .dsi .ids .3ds .3dsx .cci .cxi";}
}
