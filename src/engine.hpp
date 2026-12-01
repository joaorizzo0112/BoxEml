#pragma once
#include "storage.hpp"
#include "media.hpp"
#include "pad.hpp"
namespace ad {
fs::path bundledCore(const fs::path& base,const std::string& system);
fs::path sessionDir(const Store&,const Game&);
fs::path autoState(const Store&,const Game&);
fs::path autoPreview(const Store&,const Game&);
std::string needsFirmware(const Store&,const Game&);
int wiiProfile(const Store&,const Game&);
unsigned wiiDevice(const Store&,const Game&);
void dolphinData(const fs::path& base,const fs::path& system);
void pspData(const fs::path& base,const fs::path& system);
}
