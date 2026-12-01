#include "media.hpp"
#include "storage.hpp"
#include <fstream>
#include <set>
#include <sstream>
#include <algorithm>
#include <cstring>
#include <functional>
#include <memory>
#include "miniz/miniz.h"
namespace ad {
namespace {
std::string lower(std::string s) {
    for (char &c : s)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
uint32_t le(const uint8_t *p) {
    return p[0] | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
uint32_t be(const uint8_t *p) {
    return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}
std::vector<uint8_t> range(std::ifstream &f, uint64_t off, size_t n) {
    std::vector<uint8_t> b(n);
    f.clear();
    f.seekg(off);
    f.read((char *)b.data(), n);
    b.resize(f.gcount());
    return b;
}
struct SectorLayout { unsigned stride, payload; };
using ReadAt=std::function<std::vector<uint8_t>(uint64_t,size_t)>;
std::vector<uint8_t> sectors(const ReadAt& read, SectorLayout layout, uint32_t lba, unsigned bytes) {
    std::vector<uint8_t> data;
    while (data.size() < bytes) {
        size_t want = std::min<size_t>(2048,bytes-data.size());
        auto part = read(uint64_t(lba++)*layout.stride+layout.payload,want);
        data.insert(data.end(),part.begin(),part.end());
        if (part.size()!=want) break;
    }
    return data;
}
std::string isoId(const ReadAt& read) {
    for (auto layout : {SectorLayout{2048,0},{2352,16},{2352,24},{2336,8},{2448,24}}) {
        auto vd=sectors(read,layout,16,2048);
        if(vd.size()!=2048 || std::memcmp(vd.data()+1,"CD001",5)) continue;
        for(unsigned n=17;vd[0]!=1 && vd[0]!=255 && n<32;++n){
            vd=sectors(read,layout,n,2048);
            if(vd.size()!=2048 || std::memcmp(vd.data()+1,"CD001",5)) break;
        }
        if(vd.size()!=2048 || vd[0]!=1)continue;
        auto root=sectors(read,layout,le(vd.data()+158),std::min(le(vd.data()+166),1048576u));
        bool psxExe=false;
        for(size_t i=0;i<root.size();) {
            unsigned len=root[i];
            if(!len){i=(i/2048+1)*2048;continue;}
            if(len<34 || len>root.size()-i || unsigned(root[i+32])+33>len)break;
            auto name=lower(std::string(reinterpret_cast<char*>(root.data()+i+33),root[i+32]));
            if ((root[i+25] & 2) && name == "psp_game")
                return "psp";
            if(name.substr(0,name.find(';'))=="system.cnf"){
                auto cfg=sectors(read,layout,le(&root[i+2]),std::min(le(&root[i+10]),65536u));
                std::istringstream lines(std::string(cfg.begin(),cfg.end()));
                std::string line;while(std::getline(lines,line)){
                    auto eq=line.find('=');if(eq==line.npos)continue;
                    auto key=lower(line.substr(0,eq));
                    key.erase(std::remove_if(key.begin(),key.end(),[](unsigned char c){return std::isspace(c);}),key.end());
                    if(key=="boot2")return "ps2";
                    if(key=="boot")return "ps1";
                }
            }
            if(name.substr(0,name.find(';'))=="psx.exe")psxExe=true;
            i+=len;
        }
        if(psxExe)return "ps1";
    }
    return {};
}
std::string isoId(std::ifstream& f){return isoId([&](uint64_t off,size_t n){return range(f,off,n);});}
// Read only the ISO sectors needed for identification. Never expand a whole
// CSO into memory or a temporary ISO; index offsets remain 64 bit.
DiscImage compressedIso(const fs::path& file){
    auto source=std::make_shared<std::ifstream>(file,std::ios::binary);auto& f=*source;auto fileSize=fs::file_size(file);
    auto header=range(f,0,24);
    if(header.size()!=24||std::memcmp(header.data(),"CISO",4))throw Error("Cabeçalho CSO incompleto ou inválido.");
    uint64_t total=le(header.data()+8)|(uint64_t(le(header.data()+12))<<32);
    uint32_t start=le(header.data()+4),block=le(header.data()+16);unsigned align=header[21];
    if(start<24||start>4096||total<32768||total>uint64_t(16)*1024*1024*1024||block<2048||block>65536||(block&(block-1))||align>16||header[20]>1)
        throw Error("CSO inválido ou versão não suportada. Use CSO v1 ou ISO.");
    uint64_t blocks=(total+block-1)/block,indexEnd=uint64_t(start)+(blocks+1)*4;
    if(indexEnd>fileSize)throw Error("Índice CSO incompleto.");
    ReadAt read=[source,total,start,block,align,indexEnd,fileSize](uint64_t off,size_t n){
        auto& f=*source;
        std::vector<uint8_t> out;if(off>=total)return out;n=size_t(std::min<uint64_t>(n,total-off));out.reserve(n);
        while(out.size()<n){
            uint64_t at=off+out.size(),number=at/block;auto index=range(f,uint64_t(start)+number*4,8);
            if(index.size()!=8)throw Error("Índice CSO incompleto.");
            uint32_t entry=le(index.data());uint64_t begin=uint64_t(entry&0x7fffffff)<<align,end=uint64_t(le(index.data()+4)&0x7fffffff)<<align;
            size_t expected=size_t(std::min<uint64_t>(block,total-number*block));
            if(begin<indexEnd||end<begin||end>fileSize||end-begin>uint64_t(block)+65536)throw Error("Setor CSO inválido.");
            std::vector<uint8_t> data;
            if(entry&0x80000000){data=range(f,begin,expected);if(data.size()!=expected)throw Error("Setor CSO incompleto.");}
            else{auto packed=range(f,begin,size_t(end-begin));data.resize(expected);if(tinfl_decompress_mem_to_mem(data.data(),data.size(),packed.data(),packed.size(),0)!=expected)throw Error("Falha ao descompactar um setor CSO.");}
            size_t local=size_t(at%block),take=std::min(n-out.size(),data.size()-local);out.insert(out.end(),data.begin()+local,data.begin()+local+take);
        }return out;
    };
    return {total,std::move(read)};
}
bool allowedDisc(const std::string& id,bool wii){return id=="ps1"||id=="ps2"||(wii&&id=="wii");}
std::string chooseDisc(const std::string& hint,bool wii){
    if(allowedDisc(hint,wii)||hint=="psp")return hint;
    throw DiscChoice(wii);
}
} // namespace
DiscImage openCsoImage(const fs::path& file){return compressedIso(file);}
bool modern(const std::string &id) {
    static const std::set<std::string> ids = {"n64", "ps1", "ps2", "psp", "wii", "nds", "dsi", "3ds", "n3ds"};
    return ids.count(id);
}
int ndsUnit(const fs::path& file){
    std::ifstream f(file,std::ios::binary);f.seekg(0x12);return f.get();
}
bool opticalBin(const fs::path& file,const std::string& hint){
    if(lower(file.extension().u8string())!=".bin")return false;
    if(hint=="ps1"||hint=="ps2"||systemFolderHint(file)=="ps1"||systemFolderHint(file)=="ps2")return true;
    std::ifstream f(file,std::ios::binary);auto h=range(f,0,16);
    return (h.size()==16&&h[0]==0&&h[11]==0&&std::all_of(h.begin()+1,h.begin()+11,[](uint8_t c){return c==255;})) || !isoId(f).empty();
}
bool modernFile(const fs::path &p) {
    static const std::set<std::string> exts = {".n64", ".z64", ".v64", ".cue", ".iso",  ".chd", ".m3u",
                                               ".img", ".elf", ".exe", ".pbp", ".prx", ".cso", ".wbfs", ".rvz", ".dol",
                                               ".nds", ".dsi", ".ids", ".3ds", ".3dsx", ".cci", ".cxi"};
    return exts.count(lower(utf8(p.extension())));
}
std::string identifyMedia(const fs::path &file, const std::string &selection) {
    if (!fs::is_regular_file(file))
        throw Error("Jogo ausente: " + utf8(file.filename()));
    auto ext = lower(utf8(file.extension()));
    auto hint = modern(selection) ? selection : systemFolderHint(file);
    auto size = fs::file_size(file);
    std::ifstream f(file, std::ios::binary);
    auto b = range(f, 0, 0x5000);
    auto match = [&](size_t off, const char *s, size_t n) {
        return off + n <= b.size() && !std::memcmp(b.data() + off, s, n);
    };
    if (ext == ".n64" || ext == ".z64" || ext == ".v64") {
        if (size >= 4096 && b.size() >= 4 &&
            (be(b.data()) == 0x80371240 || be(b.data()) == 0x37804012 || be(b.data()) == 0x40123780))
            return "n64";
    } else if (ext == ".nds" || ext == ".dsi" || ext == ".ids") {
        if (b.size() >= 0x160) {
            auto fits = [&](int i) {
                auto off = le(&b[i]), len = le(&b[i + 12]);
                return len && off >= 0x160 && uint64_t(off) + len <= size;
            };
            if (fits(0x20) && fits(0x30) && (b[0x12] == 0 || b[0x12] == 2 || b[0x12] == 3))
                return hint == "dsi" || ext == ".dsi" || ext == ".ids" || b[0x12] == 3 || (b[0x12]==2&&hint!="nds") ? "dsi" : "nds";
        }
    } else if (ext == ".3dsx" || ext == ".3ds" || ext == ".cci" || ext == ".cxi") {
        if (match(0, "3DSX", 4) || match(0x100, "NCSD", 4) || match(0x100, "NCCH", 4))
            return hint == "n3ds" ? "n3ds" : "3ds";
    } else if (ext == ".iso" || ext == ".img" || ext == ".bin") {
        if (b.size() > 28 && be(&b[24]) == 0x5d1c9ea3)
            return "wii";
        auto id = isoId(f);
        if (!id.empty())
            return id;
        if(size<32768)throw Error("Imagem de disco incompleta.");
        return chooseDisc(hint,ext==".iso");
    } else if (ext == ".chd" && match(0,"MComprHD",8)) {
        if(size<124)throw Error("Cabeçalho CHD incompleto.");
        return chooseDisc(hint,false);
    } else if (ext == ".cue" || ext == ".m3u") {
        if (size > 1048576)
            throw Error("Descritor de disco muito grande.");
        f.clear();
        f.seekg(0);
        int tracks = 0;
        std::string detected;
        std::string line;
        while (std::getline(f, line)) {
            if (line.rfind("\xef\xbb\xbf", 0) == 0)
                line.erase(0, 3);
            auto a = line.find_first_not_of(" \t\r");
            if (a == line.npos)
                continue;
            line.erase(0, a);
            line.erase(line.find_last_not_of(" \t\r") + 1);
            if (ext == ".cue") {
                if (line.size()<5 || lower(line.substr(0,4))!="file" || !std::isspace(static_cast<unsigned char>(line[4])))
                    continue;
                line.erase(0, 5);
                line.erase(0, line.find_first_not_of(" \t"));
                if (line.empty())
                    throw Error("Nome de faixa vazio.");
                if (line.front() == '\"') {
                    auto q = line.find('\"', 1);
                    if (q == line.npos)
                        throw Error("Faixa inválida.");
                    line = line.substr(1, q - 1);
                } else
                    line.resize(line.find_last_of(" \t") == line.npos ? line.size()
                                                                      : line.find_last_of(" \t"));
            } else if (line[0] == '#')
                continue;
            std::replace(line.begin(), line.end(), '\\', '/');
            auto track = file.parent_path() / path(line);
            if (!fs::is_regular_file(track))
                throw Error("Faixa de disco ausente: " + line);
            std::string sys;
            if(ext==".cue"){
                std::ifstream data(track,std::ios::binary);
                if(detected.empty())sys=isoId(data);
            }else{
                if(lower(track.extension().u8string())==".m3u")throw Error("Lista de discos aninhada.");
                try{sys=identifyMedia(track,hint);}catch(const DiscChoice&){ }
                if(!sys.empty()&&!allowedDisc(sys,true))throw Error("A lista inclui mídias incompatíveis.");
            }
            if(!sys.empty()){
                if(!detected.empty()&&detected!=sys)throw Error("A lista mistura discos de consoles diferentes.");
                detected=sys;
            }
            if (++tracks > 128)
                throw Error("Descritor de disco extenso demais.");
        }
        if (tracks)
            return detected.empty()?chooseDisc(hint,ext==".m3u"):detected;
    } else if (ext == ".exe" && match(0, "PS-X EXE", 8))
        return "ps1";
    else if (ext == ".pbp" && match(0, "\0PBP", 4)){
        if(b.size()<40)throw Error("Cabeçalho PBP incompleto.");
        uint32_t previous=40;for(int i=8;i<40;i+=4){auto off=le(b.data()+i);if(off<previous||off>size)throw Error("Índice PBP inválido.");previous=off;}
        auto psar=range(f,le(b.data()+36),16);
        if(psar.size()>=8&&(!std::memcmp(psar.data(),"PSISOIMG",8)||!std::memcmp(psar.data(),"PSTITLEI",8)))return "ps1";
        auto data=range(f,le(b.data()+32),4);
        if(data.size()==4&&(!std::memcmp(data.data(),"~PSP",4)||!std::memcmp(data.data(),"\x7f" "ELF",4)))return "psp";
        if(hint=="ps1"||hint=="psp")return hint;
    }
    else if (ext == ".cso" && match(0, "CISO", 4)){
        auto image=openCsoImage(file);auto id=isoId(image.read);if(!id.empty())return id;return chooseDisc(hint,false);
    }
    else if(ext==".prx"&&(match(0,"\x7f" "ELF",4)||match(0,"~PSP",4)))return "psp";
    else if (ext == ".elf" && b.size() > 20 &&
             match(0,
                   "\x7f"
                   "ELF",
                   4)) {
        if (b[5] == 1 && b[18] == 8)
            return hint=="psp"?"psp":"ps2";
        if (b[5] == 2 && b[19] == 20)
            return "wii";
    } else if (ext==".rvz" && match(0,"RVZ\1",4)){
        if(b.size()<0x10c)throw Error("O arquivo RVZ está incompleto.");
        uint64_t container=uint64_t(be(&b[0x2c]))<<32|be(&b[0x30]);
        if(container!=size)throw Error("O tamanho do RVZ difere do cabeçalho. Confira se a cópia do disco terminou.");
        return "wii";
    } else if(ext==".wbfs" && match(0,"WBFS",4))return "wii";
    else if (ext == ".dol" && b.size() >= 256 && be(b.data()) >= 256 && be(b.data()) < size &&
             be(&b[0xe0]) >= 0x80000000)
        return "wii";
    throw Error("Arquivo incompatível com os consoles integrados: " + utf8(file.filename()));
}
} // namespace ad
