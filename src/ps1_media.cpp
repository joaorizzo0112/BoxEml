#include "media.hpp"
#include "storage.hpp"
#include "session_guard.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>
#ifdef _WIN32
#include <windows.h>
#endif
namespace ad {
namespace {
std::string strip(std::string s){
    if(s.rfind("\xef\xbb\xbf",0)==0)s.erase(0,3);
    auto first=s.find_first_not_of(" \t\r");if(first==s.npos)return {};
    return s.substr(first,s.find_last_not_of(" \t\r")-first+1);
}
std::string low(std::string s){for(auto& c:s)c=char(std::tolower((unsigned char)c));return s;}
fs::path relativeTo(const fs::path& base,std::string ref){
    std::replace(ref.begin(),ref.end(),'\\','/');auto f=(base/path(ref)).lexically_normal();
    if(!fs::is_regular_file(f))throw Error("Faixa de disco ausente: "+ref);
    return fs::absolute(f);
}
void stageTrack(const fs::path& source,const fs::path& target){
    std::error_code ec;
    if(fs::equivalent(source,target,ec))return;
    if(fs::is_regular_file(target) && fs::file_size(source)==fs::file_size(target) &&
       fs::last_write_time(source)==fs::last_write_time(target))return;
    auto tmp=target;tmp+=".part";
    fs::remove(tmp,ec);ec.clear();
    fs::create_hard_link(source,tmp,ec);
    if(ec){
        fs::copy_file(source,tmp,fs::copy_options::overwrite_existing);
        fs::last_write_time(tmp,fs::last_write_time(source));
    }
    fs::remove(target,ec);
    fs::rename(tmp,target);
}
}
fs::path preparePs1Media(const fs::path& source,const fs::path& cache){
    auto ext=low(source.extension().u8string());
    if(ext!=".cue"&&ext!=".m3u")return source;
    if(!fs::is_regular_file(source)||fs::file_size(source)>1048576)throw Error("Descritor de disco ausente ou inválido.");
    auto key=source.u8string();auto dir=cache/sha256({key.begin(),key.end()}).substr(0,12);
    fs::create_directories(dir);auto output=dir/(std::string("disco")+ext);
    std::ifstream in(source);std::string line;std::ostringstream out;unsigned count=0,tracks=0;bool pureData=true;fs::path firstTrack;
    while(std::getline(in,line)){
        line=strip(line);if(line.empty())continue;
        if(ext==".m3u"){
            if(line.front()=='#'){out<<line<<'\n';continue;}
            auto disk=relativeTo(source.parent_path(),line);
            if(low(disk.extension().u8string())==".m3u")throw Error("Lista de discos aninhada.");
            auto prepared=preparePs1Media(disk,cache);
            auto relative=prepared.lexically_relative(dir);
            if(relative.empty()){
                auto alias=dir/("cd-"+std::to_string(count+1)+disk.extension().u8string());
                stageTrack(prepared,alias);relative=alias.filename();
            }
            out<<relative.generic_u8string()<<'\n';++count;continue;
        }
        auto split=line.find_first_of(" \t");auto keyword=low(line.substr(0,split));
        if(split==line.npos)continue;
        auto args=strip(line.substr(split+1));
        if(keyword=="file"){
            if(args.empty())throw Error("Nome de faixa vazio.");
            auto end=args.front()=='"'?args.find('"',1):args.find_last_of(" \t");
            if(end==args.npos||end==0)throw Error("Referência de faixa inválida no CUE.");
            auto ref=args.front()=='"'?args.substr(1,end-1):args.substr(0,end);
            auto track=relativeTo(source.parent_path(),ref);if(!count)firstTrack=track;
            ++count;
            auto alias=dir/(count==1?std::string("disco.bin"):"faixa-"+std::to_string(count)+".bin");
            stageTrack(track,alias);
            logCore("PS1 faixa "+std::to_string(count)+": "+track.u8string()+" ("+std::to_string(fs::file_size(track))+" bytes)");
            out<<"FILE \""<<alias.filename().u8string()<<"\" "<<strip(args.substr(end+1))<<'\n';
        }else{
            for(auto& c:keyword)c=char(std::toupper((unsigned char)c));
            std::replace(args.begin(),args.end(),'\t',' ');
            if(keyword=="TRACK"){
                ++tracks;for(auto& c:args)c=char(std::toupper((unsigned char)c));
                pureData=pureData&&args.find("MODE1/2048")!=std::string::npos;
            }
            if(keyword=="PREGAP"||keyword=="POSTGAP"||(keyword=="INDEX"&&args.find("01 00:00:00")==std::string::npos))pureData=false;
            out<<keyword<<" "<<args<<'\n';
        }
    }
    if(!count)throw Error("Descritor de disco sem faixas.");
    if(ext==".cue"&&count==1&&tracks==1&&pureData){
        // PCSX ReARMed determines cooked sector size from the opened file.
        // Passing a text CUE here makes some releases read its data as 2352-byte sectors.
        output=dir/"dados.iso";
        std::error_code ec;bool linked=fs::equivalent(firstTrack,output,ec);
        if(!linked&&(!fs::is_regular_file(output)||fs::file_size(output)!=fs::file_size(firstTrack)||fs::last_write_time(output)!=fs::last_write_time(firstTrack))){
            auto tmp=output;tmp+=".part";fs::remove(tmp,ec);ec.clear();fs::create_hard_link(firstTrack,tmp,ec);
            if(ec){fs::copy_file(firstTrack,tmp,fs::copy_options::overwrite_existing);fs::last_write_time(tmp,fs::last_write_time(firstTrack));}
            if(fs::exists(output))fs::remove(output);
            fs::rename(tmp,output);
        }
    }else{
        auto content=out.str();
        atomicWrite(output,{content.begin(),content.end()},false);
        logCore("PS1 descritor preparado:\n"+content);
        // Open the data image itself so the core measures the data file.
        // The adjacent disco.cue retains the track table and CD audio.
        if(ext==".cue")output=dir/"disco.bin";
    }
    for(auto suffix:{".sbi",".sub"}){
        auto side=source;side.replace_extension(suffix);auto dest=output;dest.replace_extension(suffix);
        if(fs::is_regular_file(side))fs::copy_file(side,dest,fs::copy_options::overwrite_existing);
        else {std::error_code ignored;fs::remove(dest,ignored);}
    }
    return output;
}
}
