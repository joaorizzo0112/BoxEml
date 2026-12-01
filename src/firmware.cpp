#include "firmware.hpp"
#include "media.hpp"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <regex>
#ifdef _WIN32
#include <windows.h>
#endif
namespace ad {
std::vector<uint8_t> citraKeys(const std::vector<uint8_t>& source){
    static const std::regex slot("slot0x([0-9a-fA-F]{1,2})Key[XYN]");
    static const std::regex common("common([0-5])");
    static const std::regex secret("nfcSecret([01])(Phrase|Seed|HmacKey)");
    auto trim=[](std::string text){
        auto first=text.find_first_not_of(" \t\r");
        return first==text.npos?std::string():text.substr(first,text.find_last_not_of(" \t\r")-first+1);
    };
    std::istringstream rows(std::string(source.begin(),source.end()));
    std::ostringstream normalized;
    std::string line;
    while(std::getline(rows,line)){
        if(line.rfind("\xef\xbb\xbf",0)==0)line.erase(0,3);
        line=trim(line.substr(0,line.find('#')));
        auto equals=line.find('=');
        if(equals==line.npos)continue;
        auto name=trim(line.substr(0,equals));
        auto value=trim(line.substr(equals+1));
        if(value.rfind("0x",0)==0 || value.rfind("0X",0)==0)value.erase(0,2);
        std::smatch match;
        bool nfc=std::regex_match(name,secret);
        bool known=nfc || name=="dlpKeyY" || name=="nfcKeyY" || name=="nfcIv" ||
                   std::regex_match(name,common);
        if(std::regex_match(name,match,slot))known=std::stoul(match[1].str(),nullptr,16)<0x40;
        bool hex=!value.empty() && value.size()%2==0 &&
                 std::all_of(value.begin(),value.end(),[](unsigned char c){return std::isxdigit(c);});
        if(known && hex && (nfc || value.size()==32))normalized<<name<<"="<<value<<"\n";
    }
    auto text=normalized.str();
    return {text.begin(),text.end()};
}
const std::vector<PartSpec>& partSpecs(){
    static const std::vector<PartSpec> all={
      {Part::Ps1,"PlayStation","BIOS do PS1","","Opcional · HLE disponível"},
      {Part::Ps2,"PlayStation 2","BIOS do PS2","pcsx2/bios","Obrigatória"},
      {Part::Arm7i,"DSi","BIOS ARM7i","melonDS DS/dsi_bios7.bin","Obrigatória no modo DSi"},
      {Part::Arm9i,"DSi","BIOS ARM9i","melonDS DS/dsi_bios9.bin","Obrigatória no modo DSi"},
      {Part::DsiFw,"DSi","Firmware DSi","melonDS DS/dsi_firmware.bin","Obrigatório no modo DSi"},
      {Part::Nand,"DSi","NAND DSi","melonDS DS/dsi_nand.bin","Obrigatória no modo DSi"},
      {Part::Arm7,"DS / DSi","BIOS ARM7","melonDS DS/bios7.bin","Integrada · FreeBIOS"},
      {Part::Arm9,"DS / DSi","BIOS ARM9","melonDS DS/bios9.bin","Integrada · FreeBIOS"},
      {Part::DsFw,"DS","Firmware DS","melonDS DS/firmware.bin","Opcional"},
      {Part::Keys,"3DS / 2DS","Chaves AES","Citra/sysdata/aes_keys.txt","Para jogos criptografados"},
      {Part::Fds,"Famicom Disk System","BIOS FDS","disksys.rom","Obrigatória"},
      {Part::Lynx,"Atari Lynx","BIOS Lynx","lynxboot.img","Obrigatória"}
    };return all;
}
namespace {
const PartSpec& spec(Part p){for(const auto& item:partSpecs())if(item.id==p)return item;throw Error("Tipo de arquivo desconhecido.");}
std::string lower(std::string s){for(char& c:s)c=char(std::tolower((unsigned char)c));return s;}
const struct Fingerprint { const char* sha;Part type;const char* name; } prints[]={
#include "firmware_catalog.inc"
};
bool plausibleSize(Part p,uintmax_t n){
    switch(p){
    case Part::Ps1:return n==0x80000;case Part::Ps2:return n>=0x400000 && n<=0x800000;
    case Part::Arm7:return n==0x4000;case Part::Arm9:return n==0x1000;
    case Part::Arm7i:case Part::Arm9i:return n==0x10000;
    case Part::DsFw:return n==0x20000||n==0x40000||n==0x80000;case Part::DsiFw:return n==0x20000;
    case Part::Nand:return n==0xf000000||n==0xf000040||n==0xf580000||n==0xf580040;
    case Part::Keys:return n>0&&n<=1048576;case Part::Fds:return n==8192;case Part::Lynx:return n==512;
    }return false;
}
std::string ps2Version(const std::vector<uint8_t>& bytes){
    for(size_t start=0;start+16<=bytes.size();start+=16){
        if(memcmp(bytes.data()+start,"RESET\0",6))continue;
        uint64_t offset=0;
        for(size_t i=start;i+16<=bytes.size()&&bytes[i];i+=16){
            auto r=bytes.data()+i;
            uint32_t len=r[12]|uint32_t(r[13])<<8|uint32_t(r[14])<<16|uint32_t(r[15])<<24;
            if(offset+len>bytes.size())break;
            if(!memcmp(r,"ROMVER\0",7)&&len>=14){
                std::string ver((const char*)bytes.data()+offset,14);
                auto digits=[](unsigned char c){return std::isdigit(c);};
                if(std::all_of(ver.begin(),ver.begin()+4,digits)&&std::all_of(ver.begin()+6,ver.end(),digits))
                    return ver;
            }
            offset+=(uint64_t(len)+15)&~uint64_t(15);
        }
    }return {};
}
bool contains(const std::vector<uint8_t>& b,const char* s){
    return std::search(b.begin(),b.end(),s,s+strlen(s))!=b.end();
}
bool supportedFile(const fs::path& f){
    auto e=lower(f.extension().u8string());
    return e==".bin"||e==".rom"||e==".img"||e==".bios"||e==".nand"||e==".txt"||e==".fw"||e==".fd"||e.empty();
}
bool same(const fs::path& a,const fs::path& b){std::error_code e;return fs::equivalent(a,b,e);}
}
static FileIdentity examine(Part p,const fs::path& file){
    FileIdentity result{false,"",file,{}};
    std::error_code ec;auto n=fs::file_size(file,ec);if(ec)return result;
    if(!plausibleSize(p,n)){result.detail="Tamanho incompatível";return result;}
    result.detail="Conteúdo incompatível";
    if(p==Part::Nand){
        std::ifstream in(file,std::ios::binary);char footer[16]{};
        for(uint64_t off:{uint64_t(n-64),uint64_t(0xff800)}){
            in.clear();in.seekg(off);if(in.read(footer,16)&&!memcmp(footer,"DSi eMMC CID/CPU",16)){result.valid=true;result.detail="Rodapé da NAND identificado";break;}
        }
        if(!result.valid)result.detail="NAND sem identificação do console (rodapé no$gba)";
        return result;
    }
    const auto b=readBytes(file,size_t(n));
    if(b.empty()||std::all_of(b.begin(),b.end(),[&](auto c){return c==b.front();}))return result;
    if(p==Part::Ps2){auto ver=ps2Version(b);if(!ver.empty()){result.valid=true;result.detail="ROMVER "+ver;}}
    else if(p==Part::Keys){
        auto compatible=citraKeys(b);
        result.valid=!compatible.empty();
        result.detail=result.valid?"Campos AES compatíveis com Citra identificados":"Nenhuma chave no formato aceito pelo Citra";
    } else if(p==Part::DsFw||p==Part::DsiFw){
        bool dsi=b[0x1d]==0x57;
        bool ds=b[0x1d]==0xff||b[0x1d]==0x20||b[0x1d]==0x43||b[0x1d]==0x63;
        if(b[0x1e]==255&&b[0x1f]==255&&(p==Part::DsiFw?dsi:ds)&&(dsi||b[0x1d]==0x43||b[0x1d]==0x63||!memcmp(b.data()+8,"MAC",3))){
            result.valid=true;result.detail=dsi?"Cabeçalho DSi identificado":"Cabeçalho DS identificado";
        }
    } else if(p==Part::Fds||p==Part::Lynx){
        result.valid=true;result.detail="Tamanho compatível"; // These cores perform their own boot check.
    } else {
        auto hash=sha256(b);
        for(const auto& rec:prints)if(hash==rec.sha){
            if(rec.type==p){result.valid=true;result.detail=std::string("SHA-256 · ")+rec.name;result.standardName=rec.name;}
            return result;
        }
        if(p==Part::Ps1 && (contains(b,"Sony Computer Entertainment")||contains(b,"Sony Computer Entertainment Inc."))){result.valid=true;result.detail="Assinatura da BIOS PlayStation";result.standardName="scph-boxeml.bin";}
        if(p==Part::Arm7||p==Part::Arm9){
            if(hash=="80ae613b1cfd4cd56dd49f9e985b9788563388facaf0d0f5f78ea2b185f3f7c5" || hash=="39b4a574f4a24465fa4c7c9d2d4c847fdd46133b54528a22a7e198fe3a37e281"){result.valid=true;result.detail="Integrada · FreeBIOS";}
        }
        if(!result.valid && (p==Part::Arm7i||p==Part::Arm9i||p==Part::Arm7||p==Part::Arm9))
            result.detail="BIOS sem assinatura reconhecida";
    }
    return result;
}
FileIdentity inspectPart(Part p,const fs::path& file){
    struct Last { fs::file_time_type time; uintmax_t size; FileIdentity value; };
    static std::map<std::pair<fs::path,Part>,Last> cache;
    std::error_code ec;auto n=fs::file_size(file,ec);
    if(ec)return {false,{},file,{}};
    auto key=std::make_pair(file,p);auto time=fs::last_write_time(file,ec);
    auto old=cache.find(key);
    if(!ec && old!=cache.end()&&old->second.time==time&&old->second.size==n)return old->second.value;
    auto result=examine(p,file);
    if(!ec){if(cache.size()>8192)cache.clear();cache[key]={time,n,result};}
    return result;
}
fs::path partDestination(const Store& s,Part p,const FileIdentity& f){
    auto dest=s.systemDir/path(spec(p).dest);
    if(p==Part::Ps1)return s.systemDir/path(f.standardName.empty()?"scph-boxeml.bin":f.standardName);
    if(p==Part::Ps2)return dest/f.file.filename();
    return dest;
}
FileIdentity configuredPart(const Store& s,Part p){
    if(p!=Part::Ps1&&p!=Part::Ps2){auto file=s.systemDir/path(spec(p).dest);return inspectPart(p,file);}
    auto pref=readJson(s.root/"firmware.json",json::object()).value(p==Part::Ps1?"ps1":"ps2",std::string());
    auto dir=s.systemDir/path(spec(p).dest);
    if(!pref.empty()&&path(pref).filename()==path(pref)){
        auto f=inspectPart(p,dir/path(pref));if(f.valid)return f;
    }
    std::error_code ec;std::vector<fs::path> files;
    for(auto& e:fs::directory_iterator(s.systemDir/path(spec(p).dest),ec))
        if(e.is_regular_file(ec)&&supportedFile(e.path()) && (p==Part::Ps2||lower(e.path().extension().u8string())==".bin"))files.push_back(e.path());
    std::sort(files.begin(),files.end());
    FileIdentity invalid;
    for(const auto& f:files){
        if(p==Part::Ps1 && fs::file_size(f,ec)!=524288)continue;
        auto item=inspectPart(p,f);if(item.valid)return item;
        if(p==Part::Ps2||lower(f.filename().u8string()).find("scph")==0)invalid=item;
    }return invalid;
}
void selectPart(const Store& s,Part p,const fs::path& file){
    if(p!=Part::Ps1&&p!=Part::Ps2)return;
    auto config=s.root/"firmware.json";auto prefs=readJson(config,json::object());
    prefs[p==Part::Ps1?"ps1":"ps2"]=file.filename().u8string();writeJson(config,prefs);
}
fs::path selectedPs1Directory(const Store& s){
    auto bios=configuredPart(s,Part::Ps1);if(!bios.valid)return {};
    auto bytes=readBytes(bios.file,524288);
    auto dir=s.root/"engine-system"/"ps1"/sha256(bytes).substr(0,16);
    auto dest=dir/path(bios.standardName.empty()?"scph-boxeml.bin":bios.standardName);
    if(!fs::is_regular_file(dest)||readBytes(dest,524288)!=bytes)atomicWrite(dest,bytes,false);
    return dir;
}
void importPart(const fs::path& dest,const FileIdentity& found){
    if(!found.valid)throw Error(found.detail.empty()?"Arquivo inválido.":found.detail);
    if(same(dest,found.file))return;
    fs::create_directories(dest.parent_path());
    auto temp=dest;temp+=".import";std::error_code ec;
    fs::copy_file(found.file,temp,fs::copy_options::overwrite_existing,ec);
    if(ec){fs::remove(temp,ec);throw Error("Falha ao copiar o arquivo de sistema.");}
    try{
        if(fs::exists(dest)){auto bak=dest;bak+=".bak";fs::copy_file(dest,bak,fs::copy_options::overwrite_existing);}
#ifdef _WIN32
        if(!MoveFileExW(temp.c_str(),dest.c_str(),MOVEFILE_WRITE_THROUGH|MOVEFILE_REPLACE_EXISTING))throw Error("Arquivo de sistema em uso. Encerre o jogo e tente de novo.");
#else
        fs::rename(temp,dest);
#endif
    }catch(...){fs::remove(temp,ec);throw;}
}
unsigned discoverParts(const Store& s,const fs::path& dir){
    unsigned added=0;std::error_code ec;
    std::vector<fs::path> files;
    for(fs::recursive_directory_iterator it(dir,fs::directory_options::skip_permission_denied,ec),end;it!=end;it.increment(ec)){
        if(it->is_directory(ec) && (it.depth()>=6||it->path().filename()=="dolphin-emu")){it.disable_recursion_pending();continue;}
        if(!it->is_symlink(ec)&&it->is_regular_file(ec)&&supportedFile(it->path()))files.push_back(it->path());
    }
    std::sort(files.begin(),files.end());
    for(const auto& file:files){
        auto name=lower(file.filename().u8string());auto n=fs::file_size(file,ec);if(ec)continue;
        for(const auto& item:partSpecs()){
            if(!plausibleSize(item.id,n))continue;
            if((item.id==Part::Fds||item.id==Part::Lynx||item.id==Part::Keys)&&name!=lower(path(item.dest).filename().u8string()))continue;
            auto found=inspectPart(item.id,file);if(!found.valid)continue;
            auto dest=partDestination(s,item.id,found);
            if(same(file,dest))break;
            auto old=inspectPart(item.id,dest);
            if(!old.valid||old.detail=="Integrada · FreeBIOS"){importPart(dest,found);++added;}
            break;
        }
    }return added;
}
void prepareDsCompatibility(const fs::path& base,const Store& s){
    for(auto part:{Part::Arm7,Part::Arm9}){
        auto current=configuredPart(s,part);
        if(current.valid)continue;
        if(fs::exists(current.file))throw Error(std::string(spec(part).name)+" inválida. Substitua o arquivo em Sistemas e BIOS.");
        auto f=base/"assets/engine/freebios"/(part==Part::Arm7?"drastic_bios_arm7.bin":"drastic_bios_arm9.bin");
        auto builtin=inspectPart(part,f);importPart(current.file,builtin);
    }
}
bool useDsiMode(const Store& s,const Game& g){
    if(g.system!="dsi")return false;
    auto unit=ndsUnit(s.rom(g.id));
    if(unit==0)return false;
    if(unit==2){for(auto p:{Part::Arm7i,Part::Arm9i,Part::DsiFw,Part::Nand})if(!configuredPart(s,p).valid)return false;}
    return true;
}
}
