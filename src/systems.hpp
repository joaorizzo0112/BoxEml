#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
namespace ad {
struct System {
    const char* id;const char* name;const char* label;const char* extension;const char* core;
    unsigned achievements;unsigned width,height;float aspect;
    const char* firmware;size_t firmwareSize;
};
const std::vector<System>& systems();
const System& systemInfo(const std::string& id);
std::string systemFolderHint(const std::filesystem::path& file);
bool romCandidate(const std::filesystem::path& file);
std::string detectSystem(const std::vector<uint8_t>& bytes,const std::filesystem::path& source,const std::string& selected="");
void validateRom(const std::vector<uint8_t>& bytes,const std::string& system);
std::string romExtensions();
}
