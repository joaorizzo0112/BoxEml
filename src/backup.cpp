#include "backup.hpp"
#include "version.hpp"
#include "miniz/miniz.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <set>
namespace ad {
namespace {
constexpr uint64_t maxBackup=uint64_t(16)*1024*1024*1024;
struct RemoveTree{fs::path file;~RemoveTree(){std::error_code e;fs::remove_all(file,e);}};
using File=std::unique_ptr<FILE,decltype(&fclose)>;
File file(const fs::path& p,bool write){
#ifdef _WIN32
    auto f=_wfopen(p.c_str(),write?L"wb":L"rb");
#else
    auto f=fopen(p.c_str(),write?"wb":"rb");
#endif
    if(!f)throw Error("Não foi possível abrir "+utf8(p));return File(f,&fclose);
}
struct Zip{mz_zip_archive value{};bool writer=false,active=false;~Zip(){if(active){if(writer)mz_zip_writer_end(&value);else mz_zip_reader_end(&value);}}};
std::string nonce(){return std::to_string(std::chrono::high_resolution_clock::now().time_since_epoch().count());}
bool included(const fs::path& relative){
    if(relative.empty())return false;auto first=relative.begin()->u8string();
    return first!="logs"&&first!="engines"&&first!="backups"&&first!="ra-session.dat"&&first!="backup-restore"&&first.find(".restore-")!=0;
}
fs::path safeName(const std::string& name){
    if(name.empty()||name.size()>1800||name.find_first_of("\\:\r\n")!=std::string::npos||name.find('\0')!=std::string::npos)throw Error("Caminho inválido no backup.");
    auto p=path(name);if(p.is_absolute()||p.has_root_path())throw Error("Caminho absoluto no backup.");
    for(const auto& part:p){auto v=part.u8string();if(v==".."||v=="."||v.empty()||v.back()=='.'||v.back()==' '||v.find_first_of("<>\"|?*")!=std::string::npos)throw Error("Caminho inseguro no backup.");}
    for(const auto& part:p){
        auto name=part.u8string();if(name.size()>255||std::any_of(name.begin(),name.end(),[](unsigned char c){return c<32;}))throw Error("Nome inválido no backup.");
        auto dot=name.find('.');auto base=name.substr(0,dot);std::transform(base.begin(),base.end(),base.begin(),[](unsigned char c){return char(std::tolower(c));});
        if(base=="con"||base=="prn"||base=="aux"||base=="nul"||(base.size()==4&&(base.rfind("com",0)==0||base.rfind("lpt",0)==0)&&base[3]>='1'&&base[3]<='9'))throw Error("Nome reservado no backup.");
    }
    return p;
}
void safeParents(const fs::path& root,const fs::path& relative){
    auto current=root;
    for(const auto& p:relative){current/=p;if(fs::is_symlink(fs::symlink_status(current)))throw Error("Atalho simbólico não permitido no destino do backup.");}
}
void commit(const fs::path& temporary,const fs::path& output){
    auto previous=output;previous+=".previous-"+nonce();bool old=fs::exists(output);
    if(old)fs::rename(output,previous);
    try{fs::rename(temporary,output);}catch(...){if(old)fs::rename(previous,output);throw;}
    if(old){std::error_code e;fs::remove(previous,e);}
}
}
BackupResult exportBackup(const fs::path& root,const fs::path& destination,BackupProgress& progress){
    auto output=fs::absolute(destination),temporary=output;temporary+=".partial-"+nonce();
    if(!fs::is_directory(output.parent_path()))throw Error("A pasta de destino não existe.");
    std::vector<std::pair<fs::path,fs::path>> files;uint64_t size=0;
    for(auto& entry:fs::recursive_directory_iterator(root)){
        auto rel=entry.path().lexically_relative(root);
        if(!included(rel)||fs::is_symlink(entry.symlink_status())||!entry.is_regular_file())continue;
        if(fs::absolute(entry.path())==output)continue;
        if(entry.file_size()>uint64_t(4)*1024*1024*1024)throw Error("Um arquivo excede o limite de 4 GiB por entrada do backup.");
        safeName(rel.generic_u8string());size+=entry.file_size();if(size>maxBackup)throw Error("O backup excede o limite de 16 GiB.");files.push_back({entry.path(),rel});if(files.size()>100000)throw Error("O backup contém arquivos demais.");
    }
    progress.total=files.size();progress.done=0;
    RemoveTree cleanup{temporary};auto out=file(temporary,true);Zip z;z.writer=true;
    if(!mz_zip_writer_init_cfile(&z.value,out.get(),MZ_ZIP_FLAG_WRITE_ZIP64))throw Error("Não foi possível iniciar o ZIP.");z.active=true;
    auto manifest=json({{"format","BoxEml-backup"},{"version",1},{"application",BOXEML_VERSION},{"files",files.size()},{"bytes",size},{"created",timestamp()},{"externalGames","references"}}).dump(2);
    if(!mz_zip_writer_add_mem(&z.value,"BoxEml-backup.json",manifest.data(),manifest.size(),1))throw Error("Falha ao gravar o manifesto do backup.");
    for(auto& entry:files){auto in=file(entry.first,false);auto name="data/"+entry.second.generic_u8string();if(!mz_zip_writer_add_cfile(&z.value,name.c_str(),in.get(),fs::file_size(entry.first),nullptr,nullptr,0,1,nullptr,0,nullptr,0))throw Error("Falha ao incluir "+utf8(entry.second));progress.done++;}
    if(!mz_zip_writer_finalize_archive(&z.value))throw Error("Não foi possível finalizar o backup.");
    mz_zip_writer_end(&z.value);z.active=false;out.reset();commit(temporary,output);
    return {false,"Backup salvo: "+utf8(output)};
}
BackupResult restoreBackup(const fs::path& root,const fs::path& archive,BackupProgress& progress){
    auto in=file(archive,false);Zip z;if(!mz_zip_reader_init_cfile(&z.value,in.get(),0,0))throw Error("ZIP de backup inválido.");z.active=true;
    auto index=mz_zip_reader_locate_file(&z.value,"BoxEml-backup.json",nullptr,0);if(index<0)throw Error("Este ZIP não é um backup do BoxEml.");
    mz_zip_archive_file_stat header{};if(!mz_zip_reader_file_stat(&z.value,index,&header)||header.m_uncomp_size>65536)throw Error("Manifesto de backup inválido.");
    std::string text(size_t(header.m_uncomp_size),'\0');if(!mz_zip_reader_extract_to_mem(&z.value,index,text.data(),text.size(),0))throw Error("Manifesto corrompido.");
    auto manifest=json::parse(text);if(manifest.value("format","")!="BoxEml-backup"||manifest.value("version",0)!=1)throw Error("Versão de backup não suportada.");
    auto staging=root.parent_path()/path(".restore-"+nonce());fs::create_directories(staging);RemoveTree cleanup{staging};
    unsigned count=mz_zip_reader_get_num_files(&z.value);if(count>100001)throw Error("Backup contém arquivos demais.");progress.done=0;progress.total=count;uint64_t size=0;std::vector<fs::path> files;std::set<std::string> names;
    for(unsigned i=0;i<count;++i){
        mz_zip_archive_file_stat stat{};if(!mz_zip_reader_file_stat(&z.value,i,&stat))throw Error("Índice de backup inválido.");
        if(int(i)==index){progress.done++;continue;}
        std::string full=stat.m_filename;
        if(stat.m_is_directory){progress.done++;continue;}
        if(full.rfind("data/",0)!=0||((stat.m_external_attr>>16)&0170000)==0120000)throw Error("Entrada não permitida no backup.");
        auto rel=safeName(full.substr(5));if(!included(rel))throw Error("Entrada reservada no backup.");
        std::string normalized=rel.generic_u8string();std::transform(normalized.begin(),normalized.end(),normalized.begin(),[](unsigned char c){return char(std::tolower(c));});
        if(!names.insert(normalized).second)throw Error("Arquivo duplicado no backup.");
        size+=stat.m_uncomp_size;if(size>maxBackup||stat.m_uncomp_size>uint64_t(4)*1024*1024*1024)throw Error("Backup excede o limite de extração.");
        auto target=staging/"new"/rel;fs::create_directories(target.parent_path());if(fs::exists(target))throw Error("Conflito de nomes no backup.");
        auto out=file(target,true);if(!mz_zip_reader_extract_to_cfile(&z.value,i,out.get(),0))throw Error("Arquivo corrompido: "+utf8(rel));out.reset();files.push_back(rel);progress.done++;
    }
    if(files.size()!=manifest.value("files",size_t(0))||!fs::is_regular_file(staging/"new/library.json"))throw Error("Backup incompleto.");
    Store validate(staging/"new"); // Validate library and settings before replacing user files.
    if(fs::exists(staging/"new/experience.json")){auto prefs=readJson(staging/"new/experience.json",{});prefs.value("tvMode",false);prefs.value("vsync",false);}
    for(auto& rel:files){safeParents(root,rel);if(fs::exists(root/rel)&&!fs::is_regular_file(root/rel))throw Error("Conflito no destino: "+utf8(rel));}
    auto rollback=root.parent_path()/path("BoxEml-antes-restauracao-"+nonce()+".zip");BackupProgress before;exportBackup(root,rollback,before);
    std::vector<std::pair<fs::path,bool>> installed;
    try{
        for(auto& rel:files){auto target=root/rel,old=staging/"old"/rel;fs::create_directories(target.parent_path());bool existed=fs::exists(target);
            if(existed){fs::create_directories(old.parent_path());fs::rename(target,old);}
            installed.push_back({rel,existed});fs::rename(staging/"new"/rel,target);
        }
    }catch(...){for(auto it=installed.rbegin();it!=installed.rend();++it){std::error_code e;fs::remove(root/it->first,e);if(it->second)fs::rename(staging/"old"/it->first,root/it->first);}throw;}
    return {true,"Backup restaurado. Cópia anterior: "+utf8(rollback)};
}
}
