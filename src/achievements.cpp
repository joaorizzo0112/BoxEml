#include "achievements.hpp"
#include "media.hpp"
#include "rcheevos/include/rc_api_runtime.h"
#include "rcheevos/include/rc_consoles.h"
#include "rcheevos/include/rc_hash.h"
#include <algorithm>
#include <ctime>
#include <cstring>
#include <limits>
namespace ad {
namespace {
struct CsoStream{DiscImage image;int64_t position=0;};
rc_hash_filereader_t csoHashReader(){
    rc_hash_filereader_t reader{};
    reader.open=[](const char* file)->void*{try{return new CsoStream{openCsoImage(path(file)),0};}catch(...){return nullptr;}};
    reader.close=[](void* file){delete static_cast<CsoStream*>(file);};
    reader.tell=[](void* file)->int64_t{return static_cast<CsoStream*>(file)->position;};
    reader.seek=[](void* file,int64_t offset,int origin){
        auto& stream=*static_cast<CsoStream*>(file);int64_t base=origin==SEEK_END?int64_t(stream.image.length):origin==SEEK_CUR?stream.position:0;
        stream.position=base<0||(offset<0&&offset < -base)||(offset>0&&offset>std::numeric_limits<int64_t>::max()-base)?-1:base+offset;
    };
    reader.read=[](void* file,void* buffer,size_t bytes)->size_t{try{auto& stream=*static_cast<CsoStream*>(file);if(stream.position<0)return 0;auto data=stream.image.read(uint64_t(stream.position),bytes);if(!data.empty())std::memcpy(buffer,data.data(),data.size());stream.position+=int64_t(data.size());return data.size();}catch(...){return 0;}};
    return reader;
}
std::string secureUrl(std::string s){if(s.rfind("http://",0)==0)s.replace(0,7,"https://");return s;}
HttpRequest copyRequest(const rc_api_request_t& req){return {secureUrl(req.url?req.url:""),req.post_data?req.post_data:"",req.post_data!=nullptr};}
rc_api_server_response_t apiResponse(const HttpResponse& r){return {r.body.c_str(),r.body.size(),r.status?r.status:RC_API_SERVER_RESPONSE_CLIENT_ERROR};}
std::string encode(const std::string& s){static const char* h="0123456789ABCDEF";std::string out;for(unsigned char c:s){if(std::isalnum(c)||c=='-'||c=='_'||c=='.'||c=='~')out+=c;else{out+='%';out+=h[c>>4];out+=h[c&15];}}return out;}
std::string imageUrl(const std::string& s){if(s.rfind("/Images/",0)==0)return "https://media.retroachievements.org"+s;return secureUrl(s);}
}
std::string achievementHash(const std::vector<uint8_t>& rom,const std::string& system){
    rc_hash_iterator_t it{};rc_hash_initialize_iterator(&it,nullptr,rom.data(),rom.size());char hash[33]{};
    int ok=rc_hash_generate(hash,systemInfo(system).achievements,&it);rc_hash_destroy_iterator(&it);
    if(!ok)throw Error("Não foi possível calcular o hash RetroAchievements.");return hash;
}
std::string achievementMediaHash(const Store& store,const Game& game){
    if(!modern(game.system))return achievementHash(readBytes(store.rom(game.id),64*1024*1024),game.system);
    const auto filename=utf8(store.rom(game.id));
    rc_hash_iterator_t iterator{};
    rc_hash_initialize_iterator(&iterator,filename.c_str(),nullptr,0);
    auto ext=store.rom(game.id).extension().u8string();std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return char(std::tolower(c));});
    if(game.system=="psp"&&ext==".cso")iterator.callbacks.filereader=csoHashReader();
    char hash[33]{};
    const int ok=rc_hash_generate(hash,systemInfo(game.system).achievements,&iterator);
    rc_hash_destroy_iterator(&iterator);
    return ok?hash:"";
}
std::string gbaAchievementHash(const std::vector<uint8_t>& rom){return achievementHash(rom,"gba");}
std::string compatibilityLabel(const Game& g){switch(g.raStatus){case 1:return "Conquistas disponíveis";case 2:return "Versão não suportada";case 3:return "Sem conquistas";case 4:return "Verificação indisponível";default:return "Conquistas não verificadas";}}
std::string compatibilityExplanation(const Game& g){switch(g.raStatus){case 1:return std::to_string(g.raAchievements)+" conquistas cadastradas para este hash. Entre na conta e abra o jogo para ativar a sessão.";case 2:return "O hash não foi reconhecido. Esta versão, tradução ou modificação pode não estar cadastrada; o jogo continua funcionando normalmente.";case 3:return "A ROM foi reconhecida, mas o conjunto não possui conquistas oficiais disponíveis.";case 4:return "Não foi possível concluir a consulta. Verifique a conexão e tente novamente; isso não significa que a ROM seja incompatível.";default:return "Conecte sua conta e use Verificar biblioteca. O nome do arquivo não determina a compatibilidade.";}}
Achievements::Achievements(Store& s,Core& c,HttpTransport t):store(s),core(c),http(std::move(t)) {
    client=rc_client_create(readMemory,serverCall);if(!client)throw Error("Falha ao iniciar RetroAchievements.");
    rc_client_set_userdata(client,this);rc_client_set_hardcore_enabled(client,0);rc_client_set_allow_background_memory_reads(client,0);rc_client_set_event_handler(client,event);
}
Achievements::~Achievements(){closing=true;++epoch;http.shutdown();rc_client_destroy(client);client=nullptr;}
std::string Achievements::username()const {auto u=rc_client_get_user_info(client);return u&&u->display_name?u->display_name:"";}
uint32_t Achievements::readMemory(uint32_t a,uint8_t* b,uint32_t n,rc_client_t* c){auto& self=*static_cast<Achievements*>(rc_client_get_userdata(c));return self.core.readAchievementMemory(a,b,n);}
void Achievements::serverCall(const rc_api_request_t* req,rc_client_server_callback_t callback,void* userdata,rc_client_t* c){
    auto& self=*static_cast<Achievements*>(rc_client_get_userdata(c));
    self.http.send(copyRequest(*req),[callback,userdata](HttpResponse r){auto response=apiResponse(r);callback(&response,userdata);});
}
void Achievements::login(const std::string& user,const std::string& password,bool keep){
    if(loggingIn)return;if(user.empty()||password.empty())throw Error("Preencha usuário e senha.");
    logout();remember=keep;loggingIn=true;accountMessage="Conectando ao RetroAchievements...";
    rc_client_begin_login_with_password(client,user.c_str(),password.c_str(),loginDone,this);
}
void Achievements::resumeLogin(){auto saved=loadCredentials(store.root/"ra-session.dat");
    if(saved.empty())return;webKey=saved.value("webKey",std::string());auto user=saved.value("username",std::string()),token=saved.value("token",std::string());
    if(user.empty()||token.empty())return;remember=remembered=true;loggingIn=true;accountMessage="Restaurando sessão...";rc_client_begin_login_with_token(client,user.c_str(),token.c_str(),loginDone,this);
}
void Achievements::persist(){auto u=rc_client_get_user_info(client);if(!remember||!u)return;storeCredentials(store.root/"ra-session.dat",{{"username",u->username},{"token",u->token},{"webKey",webKey}});remembered=true;}
void Achievements::loginDone(int result,const char*,rc_client_t* c,void*){
    auto& self=*static_cast<Achievements*>(rc_client_get_userdata(c));self.loggingIn=false;if(self.closing)return;
    if(result!=RC_OK){self.accountMessage="Não foi possível entrar. Confira usuário, senha e conexão e tente novamente.";if(self.notify)self.notify(self.accountMessage,true);return;}
    self.accountMessage="Conectado como "+self.username()+" · modo casual";
    try{self.persist();}catch(const std::exception& e){if(self.notify)self.notify(e.what(),true);}
    if(self.notify)self.notify(self.accountMessage,false);self.scanLibrary();if(self.core.loaded())self.start(self.core.gameId);
}
void Achievements::logout(){++epoch;scanIds.clear();queued.clear();scanBusy=false;loggingIn=false;blocked=false;remember=remembered=false;webKey.clear();stop();rc_client_logout(client);fs::remove(store.root/"ra-session.dat");accountMessage="Conta desconectada. Capas e saves locais foram mantidos.";}
void Achievements::setWebKey(std::string key){if(!connected())throw Error("Entre na conta primeiro.");webKey=std::move(key);persist();scanLibrary();}
void Achievements::poll(){http.poll();if(!closing)rc_client_idle(client);}
void Achievements::frame(){if(!blocked&&connected()&&rc_client_is_game_loaded(client))rc_client_do_frame(client);}
void Achievements::reset(){rc_client_reset(client);}
void Achievements::stop(){rc_client_unload_game(client);currentId.clear();pendingProgress.clear();pendingHash.clear();runtimeMessage.clear();}
void Achievements::start(const std::string& id){
    stop();blocked=false;if(!connected())return;
    for(auto& c:store.cheats(id))if(c.enabled){blocked=true;runtimeMessage="Conquistas desativadas nesta sessão: cheats ativos. Desative-os e reabra o jogo.";return;}
    currentId=id;auto g=store.find(id);if(!g)return;
    try{g->raHash=achievementMediaHash(store,*g);}catch(const std::exception&){g->raHash.clear();}
    if(g->raHash.empty()){g->raStatus=4;runtimeMessage="O RetroAchievements não conseguiu identificar esta mídia. Você pode continuar jogando.";return;}
    scan(id);
    runtimeMessage="Identificando ROM e carregando conquistas...";
    rc_client_begin_load_game(client,g->raHash.c_str(),gameDone,this);
}
void Achievements::gameDone(int result,const char*,rc_client_t* c,void*){
    auto& self=*static_cast<Achievements*>(rc_client_get_userdata(c));if(self.closing)return;
    if(result!=RC_OK){self.runtimeMessage=result==RC_NO_GAME_LOADED?"ROM não reconhecida pelo RetroAchievements.":"Conquistas indisponíveis nesta sessão. Verifique a conexão e reabra o jogo.";return;}
    auto game=rc_client_get_game_info(c);if(!game||!game->id){self.runtimeMessage="Versão não suportada pelo RetroAchievements.";return;}
    if(auto local=self.store.find(self.currentId)){if(game->console_id!=systemInfo(local->system).achievements){self.blocked=true;self.runtimeMessage="O serviço retornou um jogo de outro console. A sessão de conquistas não foi ativada.";rc_client_unload_game(c);return;}}
    if(!self.core.achievementMemoryAvailable()){self.blocked=true;self.runtimeMessage="Este núcleo não disponibilizou memória para conquistas.";rc_client_unload_game(c);return;}
    rc_client_user_game_summary_t summary{};rc_client_get_user_game_summary(c,&summary);
    self.runtimeMessage=std::to_string(summary.num_unlocked_achievements)+" / "+std::to_string(summary.num_core_achievements)+" conquistas · casual";
    if(!self.pendingProgress.empty()){auto f=self.pendingProgress;auto h=self.pendingHash;self.pendingProgress.clear();self.loadProgress(f,h);}
}
void Achievements::blockCheats(){if(!connected())return;blocked=true;rc_client_unload_game(client);runtimeMessage="Conquistas desativadas nesta sessão: cheats. Desative-os e reabra o jogo.";}
void Achievements::event(const rc_client_event_t* e,rc_client_t* c){auto& self=*static_cast<Achievements*>(rc_client_get_userdata(c));if(self.closing)return;
    switch(e->type){case RC_CLIENT_EVENT_ACHIEVEMENT_TRIGGERED:if(e->achievement){self.unlockedEvents++;rc_client_user_game_summary_t summary{};rc_client_get_user_game_summary(c,&summary);self.runtimeMessage=std::to_string(summary.num_unlocked_achievements)+" / "+std::to_string(summary.num_core_achievements)+" conquistas · casual";if(self.unlockedNotice){
            auto a=e->achievement;AchievementNotice notice;notice.id=a->id;notice.points=a->points;notice.title=a->title?a->title:"";notice.description=a->description?a->description:"";notice.gameId=self.currentId;
            char url[1024]{};
            if((a->badge_name[0]||(a->badge_url&&a->badge_url[0]))&&rc_client_achievement_get_image_url(a,RC_CLIENT_ACHIEVEMENT_STATE_UNLOCKED,url,sizeof url)==RC_OK&&url[0]){
                std::string image=url;notice.badgeFile=self.store.root/"badges"/(std::to_string(a->id)+"-"+sha256({image.begin(),image.end()}).substr(0,12)+".png");
                if(!fs::exists(notice.badgeFile))self.download(image,notice.badgeFile,self.epoch);
            }
            self.unlockedNotice(notice);
        }else if(self.notify)self.notify("Conquista desbloqueada: "+std::string(e->achievement->title)+" · "+std::to_string(e->achievement->points)+" pontos",false);}break;
    case RC_CLIENT_EVENT_DISCONNECTED:if(self.notify)self.notify("RetroAchievements desconectado. Há conquistas aguardando envio nesta sessão.",true);break;
    case RC_CLIENT_EVENT_RECONNECTED:if(self.notify)self.notify("RetroAchievements reconectado. Envios pendentes concluídos.",false);break;
    case RC_CLIENT_EVENT_SERVER_ERROR:if(self.notify)self.notify("O RetroAchievements recusou uma operação. Verifique sua conexão e conta.",true);break;
    case RC_CLIENT_EVENT_RESET:self.core.reset();break;
    case RC_CLIENT_EVENT_GAME_COMPLETED:if(self.notify)self.notify("Todas as conquistas do jogo foram concluídas!",false);break;default:break;}
}
void Achievements::scanLibrary(){if(!connected())throw Error("Entre na conta para verificar a biblioteca.");for(auto& g:store.games)scan(g.id);}
void Achievements::scan(const std::string& id){if(!connected())throw Error("Entre na conta primeiro.");if(queued.insert(id).second)scanIds.push_back(id);nextScan();}
void Achievements::nextScan(){
    if(scanBusy||scanIds.empty()||closing||!connected())return;auto id=scanIds.front();scanIds.pop_front();auto g=store.find(id);
    if(!g){queued.erase(id);nextScan();return;}scanBusy=true;auto gen=epoch;
    try{if(id!=currentId||g->raHash.empty())g->raHash=achievementMediaHash(store,*g);}catch(const std::exception&){g->raHash.clear();}
    if(g->raHash.empty()){g->raStatus=4;store.save();scanBusy=false;queued.erase(id);nextScan();return;}
    rc_api_resolve_hash_request_t params{};params.game_hash=g->raHash.c_str();rc_api_request_t req{};rc_api_init_resolve_hash_request(&req,&params);auto request=copyRequest(req);rc_api_destroy_request(&req);
    http.send(std::move(request),[this,id,gen](HttpResponse response){
        if(closing||gen!=epoch)return;auto g=store.find(id);if(!g){scanBusy=false;queued.erase(id);nextScan();return;}
        rc_api_resolve_hash_response_t resolved{};auto sr=apiResponse(response);int ok=rc_api_process_resolve_hash_server_response(&resolved,&sr);unsigned gameId=resolved.game_id;bool valid=ok==RC_OK&&resolved.response.succeeded&&response.status==200;rc_api_destroy_resolve_hash_response(&resolved);
        g->raChecked=std::time(nullptr);
        if(!valid||!gameId){g->raId=0;g->raAchievements=0;g->raStatus=valid?2:4;store.save();scanBusy=false;queued.erase(id);nextScan();return;}
        g->raId=gameId;auto u=rc_client_get_user_info(client);if(!u)return;
        rc_api_fetch_game_data_request_t p{};p.username=u->username;p.api_token=u->token;p.game_id=gameId;rc_api_request_t q{};rc_api_init_fetch_game_data_request(&q,&p);auto request=copyRequest(q);rc_api_destroy_request(&q);
        http.send(std::move(request),[this,id,gen,gameId](HttpResponse response){
            if(closing||gen!=epoch)return;auto g=store.find(id);
            if(g){rc_api_fetch_game_data_response_t data{};auto sr=apiResponse(response);int ok=rc_api_process_fetch_game_data_server_response(&data,&sr);
                if(ok==RC_OK&&data.response.succeeded&&response.status==200&&data.console_id==systemInfo(g->system).achievements){g->raAchievements=0;for(unsigned i=0;i<data.num_achievements;i++)if(data.achievements[i].category==RC_ACHIEVEMENT_CATEGORY_CORE)g->raAchievements++;
                    g->raStatus=g->raAchievements?1:3;fetchArt(id,gameId,data.image_url?data.image_url:"",gen);
                }else g->raStatus=4;rc_api_destroy_fetch_game_data_response(&data);store.save();}
            scanBusy=false;queued.erase(id);nextScan();
        });
    });
}
void Achievements::download(const std::string& url,const fs::path& dest,uint64_t gen){if(url.empty())return;http.send({imageUrl(url),"",false},[this,dest,gen](HttpResponse r){
    if(closing||epoch!=gen||r.status!=200||r.body.size()<8)return;
    // Only PNG and JPEG are accepted. Decoding and dimension limits are also enforced by the UI.
    auto b=reinterpret_cast<const uint8_t*>(r.body.data());bool png=!std::memcmp(b,"\x89PNG\r\n\x1a\n",8),jpeg=b[0]==255&&b[1]==216;
    if(!png&&!jpeg)return;std::vector<uint8_t> image{b,b+r.body.size()};if(!validCoverImage(image))return;atomicWrite(dest,image,false);if(imageChanged)imageChanged(dest);
});}
void Achievements::fetchArt(const std::string& id,unsigned gameId,const std::string& icon,uint64_t gen){
    if(!fs::exists(store.gameIcon(id)))download(icon,store.gameIcon(id),gen);
    if(webKey.empty()||fs::exists(store.remoteCover(id)))return;
    auto url="https://retroachievements.org/API/API_GetGame.php?i="+std::to_string(gameId)+"&y="+encode(webKey);
    http.send({url,"",false},[this,id,gen](HttpResponse r){if(closing||gen!=epoch||r.status!=200)return;
        auto j=json::parse(r.body,nullptr,false);if(!j.is_object())return;auto s=j.value("ImageBoxArt",std::string());if(!s.empty())download(s,store.remoteCover(id),gen);
    });
}
std::vector<AchievementRow> Achievements::list()const{
    std::vector<AchievementRow> rows;auto list=rc_client_create_achievement_list(client,RC_CLIENT_ACHIEVEMENT_CATEGORY_CORE,RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_PROGRESS);if(!list)return rows;
    for(unsigned b=0;b<list->num_buckets;b++)for(unsigned i=0;i<list->buckets[b].num_achievements;i++){auto a=list->buckets[b].achievements[i];rows.push_back({a->title?a->title:"",a->description?a->description:"",a->measured_progress,a->points,bool(a->unlocked),a->bucket==RC_CLIENT_ACHIEVEMENT_BUCKET_UNSUPPORTED});}
    rc_client_destroy_achievement_list(list);return rows;
}
void Achievements::saveProgress(const fs::path& state,const std::string& hash){
    auto file=state;file.replace_extension(".rap");
    if(!connected()||blocked||!rc_client_is_game_loaded(client)){fs::remove(file);return;}
    auto n=rc_client_progress_size(client);if(n>1024*1024)return;std::vector<uint8_t> b(n);
    if(rc_client_serialize_progress_sized(client,b.data(),b.size())==RC_OK)writeJson(file,{{"hash",hash},{"user",username()},{"progress",b}});
}
void Achievements::loadProgress(const fs::path& state,const std::string& hash){
    reset();if(!connected()||blocked)return;
    if(!rc_client_is_game_loaded(client)){pendingProgress=state;pendingHash=hash;return;}
    auto file=state;file.replace_extension(".rap");
    try{auto j=readJson(file,json::object());if(j.value("hash",std::string())!=hash||j.value("user",std::string())!=username())return;
        auto b=j.at("progress").get<std::vector<uint8_t>>();if(b.size()>1024*1024||rc_client_deserialize_progress_sized(client,b.data(),b.size())!=RC_OK)reset();
    }catch(...){reset();}
}
}
