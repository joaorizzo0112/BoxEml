#pragma once
#include "storage.hpp"
namespace ad {
enum class Part { Ps1, Ps2, Arm7, Arm9, DsFw, Arm7i, Arm9i, DsiFw, Nand, Keys, Fds, Lynx };
struct PartSpec { Part id; const char* console; const char* name; const char* dest; const char* missing; };
struct FileIdentity {
    bool valid=false;
    std::string detail;
    fs::path file;
    std::string standardName;
};
const std::vector<PartSpec>& partSpecs();
FileIdentity inspectPart(Part id,const fs::path& source);
std::vector<uint8_t> citraKeys(const std::vector<uint8_t>& source);
FileIdentity configuredPart(const Store&,Part);
fs::path partDestination(const Store&,Part,const FileIdentity&);
void selectPart(const Store&,Part,const fs::path&);
fs::path selectedPs1Directory(const Store&);
void importPart(const fs::path& dest,const FileIdentity& item);
unsigned discoverParts(const Store&,const fs::path& directory);
void prepareDsCompatibility(const fs::path& base,const Store&);
bool useDsiMode(const Store&,const Game&);
}
