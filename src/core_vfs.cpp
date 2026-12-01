#include "libretro.h"
#include <SDL.h>
#include <cstdio>
#include <algorithm>
#include <climits>
#include <filesystem>
#include <string>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif
namespace fs=std::filesystem;
struct retro_vfs_file_handle { std::string name; FILE* f; };
struct retro_vfs_dir_handle {
    fs::directory_iterator next;
    fs::directory_entry entry;
    std::string name;
    bool hidden;
};
namespace {
#ifdef _WIN32
auto tell=_ftelli64;
auto seek=_fseeki64;
#else
auto tell=ftello;
auto seek=fseeko;
#endif
retro_vfs_file_handle* openFile(const char* name,unsigned mode,unsigned) {
    if (!name) return nullptr;
    const char* flags=(mode & RETRO_VFS_FILE_ACCESS_WRITE)?
        ((mode & RETRO_VFS_FILE_ACCESS_UPDATE_EXISTING)?"r+b":(mode&RETRO_VFS_FILE_ACCESS_READ)?"w+b":"wb"):"rb";
#ifdef _WIN32
    FILE* f=_wfopen(fs::u8path(name).c_str(),fs::path(flags).c_str());
#else
    FILE* f=fopen(name,flags);
#endif
    return f?new retro_vfs_file_handle{name,f}:nullptr;
}
int64_t fileSize(retro_vfs_file_handle* h) {
    auto old=tell(h->f); if(old<0||seek(h->f,0,SEEK_END)!=0)return -1;
    auto size=tell(h->f); return seek(h->f,old,SEEK_SET)==0?size:-1;
}
int64_t truncateFile(retro_vfs_file_handle* h,int64_t length) {
    if(length<0 || fflush(h->f))return -1;
#ifdef _WIN32
    return _chsize_s(_fileno(h->f),length)==0?length:-1;
#else
    return ftruncate(fileno(h->f),length)==0?length:-1;
#endif
}
int statFile(const char* name,int64_t* size) {
    std::error_code ec; auto p=fs::u8path(name); auto status=fs::status(p,ec);
    if(size)*size=0;
    if(ec||!fs::exists(status))return 0;
    if(fs::is_directory(status))return RETRO_VFS_STAT_IS_VALID|RETRO_VFS_STAT_IS_DIRECTORY;
    if(fs::is_character_file(status))return RETRO_VFS_STAT_IS_VALID|RETRO_VFS_STAT_IS_CHARACTER_SPECIAL;
    if(size&&fs::is_regular_file(status)){auto n=fs::file_size(p,ec); if(!ec)*size=static_cast<int64_t>(n);}
    return RETRO_VFS_STAT_IS_VALID;
}
retro_vfs_interface makeInterface(){
    retro_vfs_interface i{};
    i.get_path=[](retro_vfs_file_handle* h){return h->name.c_str();};
    i.open=openFile;
    i.close=[](retro_vfs_file_handle* h){int result=fclose(h->f);delete h;return result;};
    i.size=fileSize;
    i.tell=[](retro_vfs_file_handle* h)->int64_t{return tell(h->f);};
    i.seek=[](retro_vfs_file_handle* h,int64_t pos,int origin)->int64_t{return seek(h->f,pos,origin)==0?tell(h->f):-1;};
    i.read=[](retro_vfs_file_handle* h,void* buf,uint64_t n)->int64_t{auto got=fread(buf,1,n,h->f);return !got&&ferror(h->f)?-1:static_cast<int64_t>(got);};
    i.write=[](retro_vfs_file_handle* h,const void* buf,uint64_t n)->int64_t{auto got=fwrite(buf,1,n,h->f);return !got&&ferror(h->f)?-1:static_cast<int64_t>(got);};
    i.flush=[](retro_vfs_file_handle* h){return fflush(h->f);};
    i.remove=[](const char* p){std::error_code ec;return fs::remove(fs::u8path(p),ec)?0:-1;};
    i.rename=[](const char* oldName,const char* newName){std::error_code ec;fs::rename(fs::u8path(oldName),fs::u8path(newName),ec);return ec?-1:0;};
    i.truncate=truncateFile;
    i.stat=[](const char* p,int32_t* size){int64_t n=0;int result=statFile(p,&n);if(size)*size=static_cast<int32_t>(std::min<int64_t>(n,INT32_MAX));return result;};
    i.mkdir=[](const char* p){std::error_code ec;auto dir=fs::u8path(p);if(fs::create_directory(dir,ec))return 0;return fs::is_directory(dir,ec)?-2:-1;};
    i.opendir=[](const char* p,bool hidden)->retro_vfs_dir_handle*{std::error_code ec;fs::directory_iterator it(fs::u8path(p),ec);return ec?nullptr:new retro_vfs_dir_handle{it,{}, {},hidden};};
    i.readdir=[](retro_vfs_dir_handle* d){while(d->next!=fs::directory_iterator()){d->entry=*d->next;std::error_code ec;d->next.increment(ec);d->name=d->entry.path().filename().u8string();if(d->hidden||d->name.empty()||d->name[0]!='.')return true;}return false;};
    i.dirent_get_name=[](retro_vfs_dir_handle* d){return d->name.c_str();};
    i.dirent_is_dir=[](retro_vfs_dir_handle* d){std::error_code ec;return d->entry.is_directory(ec);};
    i.closedir=[](retro_vfs_dir_handle* d){delete d;return 0;};
    i.stat_64=statFile;
    return i;
}
}
namespace ad {
bool provideVfs(retro_vfs_interface_info* info,bool seekStatus){
    if(!info||info->required_interface_version>4)return false;
    static retro_vfs_interface interface=makeInterface();
    // LRPS2's FileSystem::FSeek64/FSize64 and PPSSPP's File::Fseek/GetFileSize
    // expect fseek-style status,
    // whereas older cores consume the resulting position. Keep the two
    // contracts in separate immutable interfaces; tell/size remain 64-bit.
    static retro_vfs_interface statusInterface=[](){
        auto value=makeInterface();
        value.seek=[](retro_vfs_file_handle* h,int64_t pos,int origin)->int64_t{return seek(h->f,pos,origin)==0?0:-1;};
        return value;
    }();
    info->required_interface_version=4;info->iface=seekStatus?&statusInterface:&interface;return true;
}
}
