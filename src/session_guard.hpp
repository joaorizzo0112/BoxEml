#pragma once
#include "storage.hpp"
namespace ad {
int supervise(const fs::path& executable,const fs::path& data,const std::vector<std::string>& args);
void markCore(const Store&,const Game&,const char* stage);
void clearCore(const Store&);
void logCore(const std::string&);
void closeCoreLog();
std::string recoveryMessage(const fs::path&);
}
