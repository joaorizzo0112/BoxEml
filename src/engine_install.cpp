#include "engine.hpp"
#include "miniz/miniz.h"
namespace ad {
void pspData(const fs::path& base,const fs::path& system){
    auto target=system/"PPSSPP";constexpr auto hash="5d6a5749aef756b551fadd7da5ec22b138fb7048a7b6888c805519478c3467c1";
    auto marker=target/".boxeml-assets";
    if(fs::is_regular_file(marker)&&readBytes(marker,128)==std::vector<uint8_t>(hash,hash+64)&&fs::is_regular_file(target/"compat.ini")&&fs::is_regular_file(target/"flash0/font/ltn0.pgf")&&fs::is_regular_file(target/"font_atlas.zim"))return;
    auto bytes=readBytes(base/"assets/engine/PPSSPP.zip",32*1024*1024);
    if(sha256(bytes)!=hash)throw Error("O pacote de suporte PSP está incompleto. Extraia o aplicativo completo.");
    mz_zip_archive zip{};if(!mz_zip_reader_init_mem(&zip,bytes.data(),bytes.size(),0))throw Error("Arquivos de suporte PSP ilegíveis.");
    try{
        for(mz_uint i=0;i<mz_zip_reader_get_num_files(&zip);++i){
            mz_zip_archive_file_stat st{};if(!mz_zip_reader_file_stat(&zip,i,&st))throw Error("Índice de suporte PSP inválido.");if(st.m_is_directory)continue;
            auto rel=path(st.m_filename);
            if(rel.is_absolute()||rel.lexically_normal()!=rel||rel.generic_string().rfind("PPSSPP/",0)||st.m_uncomp_size>16*1024*1024)throw Error("Caminho de suporte PSP inválido.");
            auto dest=system/rel;
            if(fs::is_regular_file(dest)&&fs::file_size(dest)==st.m_uncomp_size){auto old=readBytes(dest,16*1024*1024);if(mz_crc32(0,old.data(),old.size())==st.m_crc32)continue;}
            std::vector<uint8_t> data(size_t(st.m_uncomp_size));if(!mz_zip_reader_extract_to_mem(&zip,i,data.data(),data.size(),0))throw Error("Falha ao extrair suporte PSP.");atomicWrite(dest,data,false);
        }
        atomicWrite(marker,std::vector<uint8_t>(hash,hash+64),false);
    }catch(...){mz_zip_reader_end(&zip);throw;}
    mz_zip_reader_end(&zip);
}
void dolphinData(const fs::path &base, const fs::path &system) {
    const auto target = system / "dolphin-emu/Sys";
    if (fs::is_regular_file(target / ".boxeml-091") && fs::is_regular_file(target / "codehandler.bin") && fs::is_regular_file(target / "GC/dsp_coef.bin") && fs::is_regular_file(target / "GC/dsp_rom.bin"))
        return;
    auto bytes = readBytes(base / "assets/engine/Dolphin.zip", 8 * 1024 * 1024);
    if (sha256(bytes) != "19491992ccec9605c06def2c491f1d1cc60586981e276f762a372b1a96c46c24")
        throw Error("O pacote de dados do Dolphin está incompleto.");
    mz_zip_archive zip{};
    if (!mz_zip_reader_init_mem(&zip, bytes.data(), bytes.size(), 0))
        throw Error("Dados do Dolphin ilegíveis.");
    try {
        for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&zip); ++i) {
            mz_zip_archive_file_stat st{};
            if (!mz_zip_reader_file_stat(&zip, i, &st) || st.m_is_directory)
                continue;
            auto rel = path(st.m_filename);
            if (rel.generic_string().rfind("dolphin-emu/Sys/", 0) || rel.lexically_normal() != rel)
                continue;
            auto dest = system / rel;
            if (fs::is_regular_file(dest)&&fs::file_size(dest)==st.m_uncomp_size && [&]{auto b=readBytes(dest,8*1024*1024);return mz_crc32(0,b.data(),b.size())==st.m_crc32;}())
                continue;
            std::vector<uint8_t> data(st.m_uncomp_size);
            if (!mz_zip_reader_extract_to_mem(&zip, i, data.data(), data.size(), 0))
                throw Error("Falha ao extrair dados do Dolphin.");
            atomicWrite(dest, data, false);
        }
        atomicWrite(target / ".boxeml-091", {'1'}, false);
    } catch (...) {
        mz_zip_reader_end(&zip);
        throw;
    }
    mz_zip_reader_end(&zip);
}
}
