#include "library_tools.hpp"
#include "media.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <iomanip>
#include <sstream>
namespace ad {
namespace {
std::string lower(std::string s){std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return std::tolower(c);});return s;}
int64_t nowSeconds(){return int64_t(std::time(nullptr));}
bool ownedShot(const Store& store,const fs::path& file){std::error_code ec;return !file.empty()&&lower(utf8(file.extension()))==".png"&&!fs::is_symlink(file,ec)&&fs::is_regular_file(file,ec)&&fs::weakly_canonical(file.parent_path(),ec)==fs::weakly_canonical(store.shotsDir,ec);}
}
std::string calendarDay(int64_t seconds){auto t=std::time_t(seconds);std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm,&t);
#else
    localtime_r(&t,&tm);
#endif
    std::ostringstream out;out<<std::put_time(&tm,"%Y-%m-%d");return out.str();
}
void Store::setHotkey(ShortcutAction action,Hotkey hotkey){
    auto index=static_cast<size_t>(action);if(index>=shortcutCount||!validHotkey(hotkey))throw Error("Use uma tecla válida. Escape e teclas modificadoras isoladas são reservados.");
    for(size_t i=0;i<hotkeys.size();i++)if(i!=index&&matches(hotkeys[i],hotkey.key,hotkey.modifiers))throw Error("Este atalho já é usado em "+std::string(shortcutName(static_cast<ShortcutAction>(i)))+".");
    if(!hotkey.modifiers){
        auto used=[&](const auto& keys){return std::find(keys.begin(),keys.end(),hotkey.key)!=keys.end();};
        if(used(settings.keys)||used(defaults.keys))throw Error("Essa tecla é um comando do jogo. Use uma combinação com Ctrl, Shift ou Alt.");
        auto dir=root/"profiles";for(auto& entry:fs::directory_iterator(dir))if(entry.path().extension()==".json"){
            auto p=readJson(entry.path(),json::object());auto keys=p.value("keys",std::vector<int>{});if(used(keys))throw Error("Essa tecla está em uso em um perfil de jogo. Use uma combinação.");
        }
    }
    hotkeys[index]=hotkey;save();
}
void Store::resetHotkeys(){
    auto proposed=defaultHotkeys();
    for(auto h:proposed)if(!h.modifiers){
        auto used=[&](const auto& keys){return std::find(keys.begin(),keys.end(),h.key)!=keys.end();};
        if(used(settings.keys)||used(defaults.keys))throw Error("Um controle de jogo usa uma tecla dos atalhos padrão. Remapeie esse comando primeiro.");
        for(auto& entry:fs::directory_iterator(root/"profiles"))if(entry.path().extension()==".json"){auto p=readJson(entry.path(),json::object());auto keys=p.value("keys",std::vector<int>{});if(used(keys))throw Error("Um perfil de jogo usa uma tecla dos atalhos padrão. Remapeie esse comando primeiro.");}
    }
    hotkeys=proposed;save();
}
bool Store::reservedGameKey(int key)const{if(key==SDL_SCANCODE_ESCAPE||key==SDL_SCANCODE_LCTRL||key==SDL_SCANCODE_RCTRL||key==SDL_SCANCODE_LALT||key==SDL_SCANCODE_RALT||key==SDL_SCANCODE_LGUI||key==SDL_SCANCODE_RGUI)return true;for(auto h:hotkeys)if(!h.modifiers&&h.key==key)return true;return false;}
void Store::beginSession(const std::string& id,int64_t now){
    if(!find(id))throw Error("Jogo não encontrado.");endSession(now);if(!now)now=nowSeconds();
    activeSessionId=std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
    auto& sessions=statisticsDb["sessions"];if(sessions.size()>=10000)sessions.erase(sessions.begin());
    sessions.push_back({{"id",activeSessionId},{"gameId",id},{"started",now},{"ended",0},{"seconds",0.}});statisticsDb["names"][id]=find(id)->title;
}
void Store::recordPlay(const std::string& id,double seconds,int64_t now){
    if(!std::isfinite(seconds)||seconds<=0)return;if(!find(id))return;if(!now)now=nowSeconds();
    if(activeSessionId.empty()||statisticsDb["sessions"].back().value("gameId",std::string())!=id)beginSession(id,now);
    auto& s=statisticsDb["sessions"].back();double before=s.value("seconds",0.);if(before==0)statisticsDb["count"]=statisticsDb.value("count",uint64_t(0))+1;
    s["seconds"]=before+seconds;find(id)->seconds+=seconds;auto day=calendarDay(now);
    statisticsDb["days"][day]=statisticsDb["days"].value(day,0.)+seconds;
    statisticsDb["byGame"][id]=statisticsDb["byGame"].value(id,0.)+seconds;
}
void Store::endSession(int64_t now){if(activeSessionId.empty())return;if(!now)now=nowSeconds();if(!statisticsDb["sessions"].empty())statisticsDb["sessions"].back()["ended"]=now;activeSessionId.clear();}
void FolderImport::begin(const fs::path& folder){
    if(!fs::is_directory(folder))throw Error("Selecione uma pasta válida.");directory=folder;scanned=files=created=duplicates=failed=0;errors.clear();choices.clear();canceled=false;
    std::error_code ec;cursor=fs::recursive_directory_iterator(folder,fs::directory_options::skip_permission_denied,ec);if(ec)throw Error("Não foi possível ler essa pasta.");active=cursor!=end;
}
void FolderImport::step(Store& store){
    if(!active)return;std::error_code ec;
    for(int n=0;n<64&&cursor!=end;n++){
        auto entry=*cursor;scanned++;bool skip=false;
        if(entry.is_directory(ec)&&fs::weakly_canonical(entry.path(),ec)==fs::weakly_canonical(store.gamesDir,ec)){cursor.disable_recursion_pending();skip=true;}
        auto file=entry.path();bool regular=!skip&&!entry.is_symlink(ec)&&entry.is_regular_file(ec);cursor.increment(ec);if(ec){failed++;if(errors.size()<20)errors.push_back("Uma subpasta não pôde ser acessada.");ec.clear();}
        auto ext=lower(utf8(file.extension()));if(!regular||!romCandidate(file))continue;
        files++;auto before=store.games.size();try{auto ids=store.importFile(file);auto added=store.games.size()-before;created+=added;duplicates+=ids.size()>added?ids.size()-added:0;}
        catch(const DiscChoice& choice){choices.emplace_back(file,choice.allowWii);}
        catch(const std::exception& e){created+=store.games.size()-before;failed++;if(errors.size()<20)errors.push_back(utf8(file.filename())+": "+e.what());}
        if(cursor==end)active=false;return;
    }
    if(cursor==end)active=false;
}
void Store::registerShot(const fs::path& file,const std::string& id){
    if(!ownedShot(*this,file)||!find(id))throw Error("Captura inválida.");auto j=readJson(root/"screenshots.json",json::object());j[utf8(file.filename())]={{"gameId",id},{"title",find(id)->title},{"date",timestamp()}};writeJson(root/"screenshots.json",j);
}
std::vector<Shot> Store::screenshots()const{
    auto index=readJson(root/"screenshots.json",json::object());std::vector<Shot> result;
    for(auto& entry:fs::directory_iterator(shotsDir))if(ownedShot(*this,entry.path())){
        auto filename=utf8(entry.path().filename());Shot shot{entry.path(),"","Sem jogo associado",utf8(entry.path().stem())};
        if(index.contains(filename)){auto meta=index[filename];shot.gameId=meta.value("gameId",std::string());shot.title=meta.value("title",shot.title);shot.date=meta.value("date",shot.date);}
        else{for(auto& g:games)if(filename.rfind(g.id+"-",0)==0||filename.rfind(g.id.substr(0,12)+"-",0)==0){shot.gameId=g.id;shot.title=g.title;shot.date=utf8(entry.path().stem()).substr(filename.rfind(g.id+"-",0)==0?65:13);break;}}
        for(auto& g:games)if(g.id==shot.gameId){shot.title=g.title;break;}result.push_back(std::move(shot));
    }
    std::sort(result.begin(),result.end(),[](auto& a,auto& b){return fs::last_write_time(a.file)>fs::last_write_time(b.file);});return result;
}
void Store::deleteShot(const fs::path& file){if(!ownedShot(*this,file))throw Error("A captura não pertence à galeria.");fs::remove(file);auto index=readJson(root/"screenshots.json",json::object());index.erase(utf8(file.filename()));writeJson(root/"screenshots.json",index);}
void Store::exportShot(const fs::path& source,const fs::path& destination)const{if(!ownedShot(*this,source))throw Error("Captura não encontrada na galeria.");if(fs::absolute(source).lexically_normal()==fs::absolute(destination).lexically_normal())return;atomicWrite(destination,readBytes(source,8*1024*1024));}
}
