#include "storage.hpp"
#include "media.hpp"
#include "picosha2.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#include "stb_image.h"
#include "miniz/miniz.h"
#include <algorithm>
#include <chrono>
#include <cctype>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace ad {
std::string utf8(const fs::path& p) { return p.u8string(); }
fs::path path(const std::string& s) { return fs::u8path(s); }
std::string sha256(const std::vector<uint8_t>& b) { return picosha2::hash256_hex_string(b); }
std::vector<uint8_t> readBytes(const fs::path& p, size_t maximum) {
    std::ifstream f(p,std::ios::binary|std::ios::ate);
    if(!f) throw Error("Não foi possível abrir: "+utf8(p.filename()));
    auto n=f.tellg();
    if(n<0 || static_cast<uint64_t>(n)>maximum) throw Error("Arquivo maior que o limite permitido.");
    std::vector<uint8_t> b(static_cast<size_t>(n)); f.seekg(0);
    if(!b.empty() && !f.read(reinterpret_cast<char*>(b.data()),b.size())) throw Error("Falha na leitura do arquivo.");
    return b;
}
void atomicWrite(const fs::path& p, const std::vector<uint8_t>& bytes, bool backup) {
    fs::create_directories(p.parent_path()); auto tmp=p;tmp+=".tmp";
    {std::ofstream f(tmp,std::ios::binary|std::ios::trunc);
     if(!f || (!bytes.empty() && !f.write(reinterpret_cast<const char*>(bytes.data()),bytes.size())))
         throw Error("Falha ao gravar "+utf8(p.filename())+". Verifique o espaço disponível.");
     f.flush(); if(!f) throw Error("Não foi possível concluir a gravação.");}
    if(backup && fs::exists(p)) fs::copy_file(p,fs::path(p).concat(".bak"),fs::copy_options::overwrite_existing);
#ifdef _WIN32
    for(unsigned attempt=0;;++attempt){
        if(MoveFileExW(tmp.c_str(),p.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))break;
        auto reason=GetLastError();
        if(attempt<6 && (reason==ERROR_LOCK_VIOLATION||reason==ERROR_SHARING_VIOLATION)){Sleep(15u*(attempt+1));continue;}
        std::error_code ignored;fs::remove(tmp,ignored);
        throw Error("Falha ao substituir "+utf8(p.filename())+" (Windows "+std::to_string(reason)+"). A cópia anterior foi preservada.");
    }
#else
    fs::rename(tmp,p);
#endif
}
void writeJson(const fs::path& p, const json& v) {auto s=v.dump(2);atomicWrite(p,{s.begin(),s.end()});}
json readJson(const fs::path& p, json fallback) {
    if(!fs::exists(p)) return fallback;
    try {return json::parse(readBytes(p,8*1024*1024));}
    catch(...) {
        auto bak=fs::path(p).concat(".bak");
        if(fs::exists(bak)) {try {return json::parse(readBytes(bak,8*1024*1024));} catch(...) {}}
        throw Error("Arquivo de dados inválido: "+utf8(p.filename())+". O original foi preservado.");
    }
}
bool validCoverImage(const std::vector<uint8_t>& b) {
    if(b.empty()||b.size()>8*1024*1024)return false;int w=0,h=0,n=0;
    if(!stbi_info_from_memory(b.data(),int(b.size()),&w,&h,&n)||w<1||h<1||w>2048||h>2048)return false;
    auto pixels=stbi_load_from_memory(b.data(),int(b.size()),&w,&h,&n,4);if(!pixels)return false;stbi_image_free(pixels);return true;
}
std::string timestamp() {
    auto t=std::time(nullptr); std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm,&t);
#else
    localtime_r(&t,&tm);
#endif
    std::ostringstream s;s<<std::put_time(&tm,"%Y-%m-%d_%H-%M-%S");return s.str();
}
std::string duration(double s) {
    int n=static_cast<int>(s);if(n<60)return std::to_string(n)+" s";
    if(n<3600)return std::to_string(n/60)+" min";
    return std::to_string(n/3600)+" h "+std::to_string((n%3600)/60)+" min";
}
void to_json(json& j,const Game& g) {j={{"id",g.id},{"title",g.title},{"code",g.code},{"favorite",g.favorite},{"seconds",g.seconds},{"lastPlayed",g.lastPlayed},{"raHash",g.raHash},{"raId",g.raId},{"raAchievements",g.raAchievements},{"raStatus",g.raStatus},{"raChecked",g.raChecked},{"system",g.system},{"source",g.source},{"discs",g.discs},{"contentHash",g.contentHash.empty()&&g.source.empty()?g.id:g.contentHash}};}
void from_json(const json& j,Game& g) {
    g.id=j.at("id").get<std::string>();g.title=j.value("title",std::string("Sem título"));g.code=j.value("code",std::string());
    g.source=j.value("source",std::string());g.discs=j.value("discs",std::vector<std::string>{});if(g.discs.size()>7)throw Error("Grupo de discos muito grande.");g.system=j.value("system",std::string("gba"));systemInfo(g.system);g.contentHash=j.value("contentHash",g.id);
    g.raHash=j.value("raHash",std::string());g.raId=j.value("raId",0u);g.raAchievements=j.value("raAchievements",0u);g.raStatus=std::clamp(j.value("raStatus",0),0,4);g.raChecked=j.value("raChecked",int64_t(0));
    g.favorite=j.value("favorite",false);g.seconds=std::max(0.,j.value("seconds",0.));g.lastPlayed=j.value("lastPlayed",int64_t(0));
    if(g.id.size()!=64 || g.id.find_first_not_of("0123456789abcdef")!=std::string::npos)throw Error("Identificador de jogo inválido.");
}
void to_json(json& j,const Cheat& c){j={{"name",c.name},{"code",c.code},{"enabled",c.enabled}};}
void from_json(const json& j,Cheat& c){c.name=j.value("name",std::string("Código"));c.code=j.value("code",std::string());c.enabled=j.value("enabled",true);}
namespace {
Settings decodeSettings(const json& c, Settings settings={}) {
    settings.volume=std::clamp(c.value("volume",70),0,100);settings.speed=std::clamp(c.value("speed",2),2,8);
    settings.filter=std::clamp(c.value("filter",3),0,3);settings.slot=std::clamp(c.value("slot",1),1,9);
    if(!c.contains("videoVersion")&&settings.filter==0)settings.filter=3;
    settings.videoMode=std::clamp(c.value("videoMode",0),0,2);settings.smoothing=std::clamp(c.value("smoothing",70),0,100);
    settings.solar=std::clamp(c.value("solar",0),0,10);
    settings.integerScale=c.value("integerScale",false);settings.rewind=c.value("rewind",true);
    settings.pauseUnfocused=c.value("pauseUnfocused",true);settings.autoResume=c.value("autoResume",false);
    auto mapping=[&](const char* field,auto& destination,int maximum){
        if(!c.contains(field)||!c[field].is_array()||(c[field].size()!=10&&c[field].size()!=12))return;
        auto values=c[field].get<std::vector<int>>();bool ok=true;
        for(int value:values)if(value<(maximum==512?1:0)||value>=maximum)ok=false;
        auto sorted=values;std::sort(sorted.begin(),sorted.end());if(std::adjacent_find(sorted.begin(),sorted.end())!=sorted.end())ok=false;
        if(!ok)return;auto result=destination;std::copy(values.begin(),values.end(),result.begin());
        for(size_t i=values.size();i<result.size();i++){
            if(std::find(result.begin(),result.begin()+i,result[i])!=result.begin()+i){
                for(int value=(maximum==512?4:0);value<maximum;value++)if(std::find(result.begin(),result.begin()+i,value)==result.begin()+i){result[i]=value;break;}
            }
        }destination=result;
    };
    mapping("keys",settings.keys,512);mapping("padButtons",settings.padButtons,21);
    settings.windowImageWidth=c.value("windowImageWidth",0);
    if(settings.windowImageWidth!=720&&settings.windowImageWidth!=960&&settings.windowImageWidth!=1440)settings.windowImageWidth=0;
    settings.showPerformance=c.value("showPerformance",false);
    settings.efficientPresentation=c.value("efficientPresentation",true);
    settings.screenEffect=std::clamp(c.value("screenEffect",0),0,2);settings.effectStrength=std::clamp(c.value("effectStrength",35),0,100);
    settings.deadZone=std::clamp(c.value("deadZone",12000),1000,30000);
    auto colors=c.value("colors",json::object());settings.colors=boundedColors({colors.value("brightness",0),colors.value("contrast",100),colors.value("saturation",100),colors.value("temperature",0)});
    if(c.contains("graphics")&&c["graphics"].is_object()){
        const auto& g=c["graphics"];
        settings.graphics.enabled=g.value("enabled",false);
        settings.graphics.preset=std::clamp(g.value("preset",0),0,3);
        settings.graphics.resolution=std::clamp(g.value("resolution",1),1,4);
        settings.graphics.software=g.value("software",false);
        settings.graphics.anisotropic=std::clamp(g.value("anisotropic",0),0,4);
        settings.graphics.textureFilter=std::clamp(g.value("textureFilter",1),0,2);
        settings.graphics.deinterlace=std::clamp(g.value("deinterlace",0),0,3);
    }
    return settings;
}
json encodeSettings(const Settings& s) {
    return {{"graphics",{{"enabled",s.graphics.enabled},{"preset",s.graphics.preset},{"resolution",s.graphics.resolution},
        {"software",s.graphics.software},{"anisotropic",s.graphics.anisotropic},{"textureFilter",s.graphics.textureFilter},{"deinterlace",s.graphics.deinterlace}}},
        {"efficientPresentation",s.efficientPresentation},{"screenEffect",s.screenEffect},{"effectStrength",s.effectStrength},{"version",2},{"videoVersion",1},{"videoMode",s.videoMode},{"smoothing",s.smoothing},{"volume",s.volume},{"speed",s.speed},{"filter",s.filter},{"slot",s.slot},{"solar",s.solar},
        {"integerScale",s.integerScale},{"rewind",s.rewind},{"pauseUnfocused",s.pauseUnfocused},{"autoResume",s.autoResume},{"keys",s.keys},{"padButtons",s.padButtons},{"windowImageWidth",s.windowImageWidth},{"showPerformance",s.showPerformance},{"deadZone",s.deadZone},{"colors",{{"brightness",s.colors.brightness},{"contrast",s.colors.contrast},{"saturation",s.colors.saturation},{"temperature",s.colors.temperature}}}};
}
}
Store::Store(const fs::path& d):root(d),gamesDir(d/"games"),savesDir(d/"saves"),statesDir(d/"states"),shotsDir(d/"screenshots"),systemDir(d/"system") {
    for(auto p:{root,gamesDir,savesDir,statesDir,shotsDir,systemDir,root/"covers",root/"history",root/"profiles"})fs::create_directories(p);
    games=readJson(root/"library.json",json::array()).get<std::vector<Game>>();
    settings=decodeSettings(readJson(root/"settings.json",json::object()));defaults=settings;
    auto keys=readJson(root/"hotkeys.json",json::array());
    if(keys.is_array()&&(keys.size()==shortcutCount||keys.size()==12)){auto proposed=hotkeys;bool ok=true;for(size_t i=0;i<keys.size();i++){proposed[i]={keys[i].value("key",0),keys[i].value("modifiers",0u)};if(!validHotkey(proposed[i]))ok=false;for(size_t k=0;k<i;k++)if(matches(proposed[k],proposed[i].key,proposed[i].modifiers))ok=false;}if(ok){
        for(size_t i=keys.size();i<shortcutCount;i++){
            auto used=[&](Hotkey h){return std::any_of(proposed.begin(),proposed.begin()+i,[&](Hotkey old){return matches(old,h.key,h.modifiers);});};
            if(used(proposed[i]))for(int key=SDL_SCANCODE_F2;key<=SDL_SCANCODE_F12;++key)
                if(!used({key,1})){proposed[i]={key,1};break;}
        }
        hotkeys=proposed;
    }}
    statisticsDb=readJson(root/"statistics.json",{{"version",1},{"sessions",json::array()},{"days",json::object()},{"byGame",json::object()},{"names",json::object()},{"count",0}});
}
void Store::save() {
    writeJson(root/"library.json",games);
    json keys=json::array();for(auto h:hotkeys)keys.push_back({{"key",h.key},{"modifiers",h.modifiers}});writeJson(root/"hotkeys.json",keys);
    writeJson(root/"statistics.json",statisticsDb);
    if(!profileId.empty())writeJson(root/"profiles"/(profileId+".json"),encodeSettings(settings));
    writeJson(root/"settings.json",encodeSettings(profileId.empty()?settings:defaults));
}
Settings Store::settingsForGame(const std::string& id) const {
    if(profileId==id)return settings;
    auto base=profileId.empty()?settings:defaults;
    return decodeSettings(readJson(root/"profiles"/(id+".json"),encodeSettings(base)),base);
}
void Store::saveGameGraphics(const std::string& id,const Settings& draft) {
    auto* game=find(id);if(!game)throw Error("Jogo não encontrado.");
    auto next=settingsForGame(id);
    next.graphics=boundedGraphics(draft.graphics,game->system);
    next.filter=std::clamp(draft.filter,0,3);
    next.videoMode=std::clamp(draft.videoMode,0,2);
    next.integerScale=next.videoMode==1;
    next.showPerformance=draft.showPerformance;
    next.efficientPresentation=draft.efficientPresentation;
    next.screenEffect=std::clamp(draft.screenEffect,0,2);next.effectStrength=std::clamp(draft.effectStrength,0,100);
    writeJson(root/"profiles"/(id+".json"),encodeSettings(next));
    if(profileId==id)settings=next;
}
void Store::beginProfile(const std::string& id) {
    if(!find(id))throw Error("Jogo não encontrado.");
    if(profileId==id)return;
    endProfile();defaults=settings;profileId=id;
    settings=decodeSettings(readJson(root/"profiles"/(id+".json"),encodeSettings(defaults)),defaults);
}
void Store::endProfile() { if(profileId.empty())return;save();settings=defaults;profileId.clear(); }
bool Store::hasProfile(const std::string& id)const{return fs::exists(root/"profiles"/(id+".json"));}
fs::path Store::cover(const std::string& id)const{return root/"covers"/(id+".local");}
fs::path Store::remoteCover(const std::string& id)const{return root/"covers"/(id+"-box.png");}
fs::path Store::gameIcon(const std::string& id)const{return root/"covers"/(id+"-icon.png");}
std::vector<HistoryEntry> Store::history(const std::string& id)const {
    std::vector<HistoryEntry> result;auto dir=root/"history"/id;if(!fs::exists(dir))return result;
    for(auto& p:fs::directory_iterator(dir))if(p.path().extension()==".json") {
        try{auto j=readJson(p.path(),json::object());auto f=p.path();f.replace_extension(j.value("state",false)?".state":".sav");
            if(fs::is_regular_file(f))result.push_back({f,j.value("label",std::string("Save")),j.value("date",std::string()),j.value("state",false)});
        }catch(...){} // An interrupted entry must not hide other backups.
    }
    std::sort(result.begin(),result.end(),[](auto& a,auto& b){return a.file.filename()>b.file.filename();});return result;
}
void Store::archive(const std::string& id,const fs::path& file,const std::string& label) {
    if(!fs::is_regular_file(file))return;
    auto dir=root/"history"/id;fs::create_directories(dir);
    auto number=std::chrono::system_clock::now().time_since_epoch().count();
    auto ext=file.extension()==".srm"?std::string(".sav"):utf8(file.extension());
    auto dest=dir/(std::to_string(number)+ext);
    while(fs::exists(dest))dest=dir/(std::to_string(++number)+ext);
    fs::copy_file(file,dest);
    for(auto ext:{".png",".rap"}){auto src=file;src.replace_extension(ext);auto dst=dest;dst.replace_extension(ext);if(fs::is_regular_file(src))atomicWrite(dst,readBytes(src,8*1024*1024),false);}
    auto meta=dest;meta.replace_extension(".json");writeJson(meta,{{"label",label},{"date",timestamp()},{"state",file.extension()==".state"}});
    auto entries=history(id);for(size_t i=20;i<entries.size();i++)for(auto ext:{".sav",".state",".png",".rap",".json",".json.bak"}){auto p=entries[i].file;p.replace_extension(ext);fs::remove(p);}
}
Game* Store::find(const std::string& id){for(auto& g:games)if(g.id==id)return &g;return nullptr;}
fs::path Store::rom(const std::string& id)const{for(auto& g:games)if(g.id==id)return g.source.empty()?gamesDir/(id+"."+systemInfo(g.system).extension):path(g.source);return gamesDir/(id+".gba");}
fs::path Store::sav(const std::string& id)const{
    for(const auto& g:games)if(g.id==id&&modern(g.system))
        return root/"engine-games"/id/"saves"/path(utf8(path(g.source).stem())+".srm");
    return savesDir/(id+".sav");
}
fs::path Store::state(const std::string& id,int slot)const{return statesDir/id/(slot==0?"auto.state":"slot-"+std::to_string(slot)+".state");}
fs::path Store::thumbnail(const std::string& id,int slot)const{auto p=state(id,slot);p.replace_extension(".png");return p;}
std::string Store::importRom(const std::vector<uint8_t>& b,std::string title,const std::string& system) {
    validateRom(b,system);auto hash=sha256(b);auto id=hash;
    if(system!="gba"){std::vector<uint8_t> tagged(system.begin(),system.end());tagged.push_back(0);tagged.insert(tagged.end(),b.begin(),b.end());id=sha256(tagged);}
    if(find(id))return id;
    std::string code;if(system=="gba"){for(size_t i=0xAC;i<0xB0;i++)if(b[i]>=32&&b[i]<=126)code+=char(b[i]);if(title.empty())for(size_t i=0xA0;i<0xAC;i++)if(b[i]>=32&&b[i]<=126)title+=char(b[i]);}
    if(title.empty())title="Sem título";
    Game game;game.id=id;game.title=title;game.code=code;game.system=system;game.contentHash=hash;
    atomicWrite(gamesDir/(id+"."+systemInfo(system).extension),b,false);games.push_back(std::move(game));save();return id;
}
void Store::setGameSystem(Game& g,const std::string& system){
    if(g.system==system)return;
    auto old=g;g.system=system;g.raId=g.raAchievements=g.raStatus=0;g.raHash.clear();g.raChecked=0;
    try{save();}catch(...){g=std::move(old);throw;}
}
std::vector<std::string> Store::importFile(const fs::path& source,const std::string& selectedSystem) {
    auto ext=utf8(source.extension());std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return std::tolower(c);});
    if(modernFile(source)||opticalBin(source,selectedSystem)){
        auto system=identifyMedia(source,selectedSystem);auto original=utf8(fs::weakly_canonical(source));auto key=original;
#ifdef _WIN32
        std::transform(key.begin(),key.end(),key.begin(),[](unsigned char c){return std::tolower(c);});
#endif
        if(system=="ps1"||system=="ps2"||system=="psp"||system=="wii"){
            for(auto& existing:games)if(!existing.source.empty()){
                std::error_code ec;if(fs::equivalent(source,path(existing.source),ec)){setGameSystem(existing,system);return {existing.id};}
            }
        }
        key=(system=="n3ds"?"3ds":system)+"/file/"+key;auto id=sha256({key.begin(),key.end()});if(find(id))return {id};Game g;g.id=id;g.source=original;g.system=system;g.title=utf8(source.stem());games.push_back(g);try{save();}catch(...){games.pop_back();throw;}return {id};
    }
    if(ext!=".zip"){
        auto bytes=readBytes(source,64*1024*1024);auto system=detectSystem(bytes,source,(ext==".bin"||ext==".rom")?selectedSystem:std::string());return {importRom(bytes,utf8(source.stem()),system)};
    }
    auto b=readBytes(source,64*1024*1024);mz_zip_archive z{};
    if(!mz_zip_reader_init_mem(&z,b.data(),b.size(),0))throw Error("O arquivo ZIP está inválido.");
    std::vector<std::string> ids;
    try {
        unsigned total=mz_zip_reader_get_num_files(&z);if(total>1024)throw Error("ZIP com arquivos demais. Use um arquivo menor.");size_t expanded=0;
        for(unsigned i=0;i<total;i++){
            mz_zip_archive_file_stat st{};if(!mz_zip_reader_file_stat(&z,i,&st))throw Error("Falha na leitura do ZIP.");
            auto inner=path(st.m_filename);if(modernFile(inner))continue;auto name=source.parent_path()/inner;
            auto entryExt=utf8(name.extension());std::transform(entryExt.begin(),entryExt.end(),entryExt.begin(),[](unsigned char c){return std::tolower(c);});bool raw=entryExt==".bin"||entryExt==".rom";
            if(mz_zip_reader_is_file_a_directory(&z,i)||(!romCandidate(name)&&!(raw&&!selectedSystem.empty()))||entryExt==".zip")continue;
            if(st.m_uncomp_size<64||st.m_uncomp_size>64*1024*1024||(expanded+=st.m_uncomp_size)>128*1024*1024)throw Error("Conteúdo do ZIP excede o limite. Importe os jogos separadamente.");
            std::vector<uint8_t> data(static_cast<size_t>(st.m_uncomp_size));
            if(!mz_zip_reader_extract_to_mem(&z,i,data.data(),data.size(),0))throw Error("Falha ao extrair a ROM do ZIP.");
            ids.push_back(importRom(data,utf8(inner.stem()),detectSystem(data,name,raw?selectedSystem:std::string())));
        }
    }catch(...){mz_zip_reader_end(&z);throw;}
    mz_zip_reader_end(&z);if(ids.empty())throw Error("Extraia o ZIP para adicionar discos ou jogos de N64, DS e 3DS. Nenhum cartucho importável foi encontrado.");return ids;
}
std::vector<Cheat> Store::cheats(const std::string& id)const{return readJson(root/"cheats"/(id+".json"),json::array()).get<std::vector<Cheat>>();}
void Store::saveCheats(const std::string& id,const std::vector<Cheat>& c){writeJson(root/"cheats"/(id+".json"),c);}
bool validCheat(const std::string& in,std::string& normalized) {
    normalized.clear();std::istringstream lines(in);std::string line;int n=0;
    while(std::getline(lines,line)) {
        std::string hex;for(unsigned char c:line){if(std::isxdigit(c))hex+=char(std::toupper(c));else if(!std::isspace(c))return false;}
        if(hex.empty())continue;if(hex.size()!=12 && hex.size()!=16)return false;
        if(n++)normalized+='+';normalized+=hex.substr(0,8)+" "+hex.substr(8);
    }
    return n>0 && n<=128;
}
}
