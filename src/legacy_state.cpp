#include "storage.hpp"
#include "miniz/miniz.h"
#include <cstring>
namespace ad {
namespace {
uint32_t little32(const uint8_t* p){
    return uint32_t(p[0]) | uint32_t(p[1])<<8 | uint32_t(p[2])<<16 | uint32_t(p[3])<<24;
}
constexpr size_t limit=256u*1024u*1024u;
}
std::vector<uint8_t> readLegacyState(const fs::path& file){
    auto bytes=readBytes(file,limit);
    if(bytes.size()>=20 && std::memcmp(bytes.data(),"#RZIPv\1#",8)==0){
        uint32_t chunk=little32(bytes.data()+8), size=little32(bytes.data()+12);
        if(!size||size>limit||!chunk||chunk>4*1024*1024||little32(bytes.data()+16))
            throw Error("Tamanho inválido no estado compactado da versão anterior.");
        std::vector<uint8_t> out(size);
        size_t offset=20,written=0;
        while(written<size && offset+4<=bytes.size()){
            uint32_t compressed=little32(bytes.data()+offset);offset+=4;
            mz_ulong expected=std::min<size_t>(chunk,size-written), actual=expected;
            if(!compressed||compressed>bytes.size()-offset||
               mz_uncompress(out.data()+written,&actual,bytes.data()+offset,compressed)!=MZ_OK||actual!=expected)
                throw Error("Falha ao ler um bloco do estado anterior.");
            written+=actual;offset+=compressed;
        }
        if(written!=size||offset!=bytes.size())throw Error("Estado anterior incompleto.");
        bytes.swap(out);
    }
    if(bytes.size()>=8 && std::memcmp(bytes.data(),"RASTATE\1",8)==0){
        size_t offset=8;
        while(offset+8<=bytes.size()){
            auto block=bytes.data()+offset;
            uint32_t size=little32(block+4);
            offset+=8;
            if(!size||size>bytes.size()-offset) break;
            if(std::memcmp(block,"MEM ",4)==0)return {bytes.begin()+offset,bytes.begin()+offset+size};
            offset+=(size_t(size)+7)&~size_t(7);
        }
        throw Error("O estado anterior não contém a memória deste jogo.");
    }
    return bytes;
}
}
