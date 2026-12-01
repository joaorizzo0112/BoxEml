#pragma once
#include <filesystem>
#include <string>
#include <stdexcept>
#include <functional>
#include <vector>
#include <cstdint>
namespace ad {
struct DiscChoice : std::runtime_error {
    bool allowWii;
    explicit DiscChoice(bool wii):std::runtime_error("Escolha o console deste disco."),allowWii(wii){}
};
std::filesystem::path preparePs1Media(const std::filesystem::path&,const std::filesystem::path&);
int ndsUnit(const std::filesystem::path&);
bool opticalBin(const std::filesystem::path&,const std::string& hint);
bool modern(const std::string &);
bool modernFile(const std::filesystem::path &);
std::string identifyMedia(const std::filesystem::path &, const std::string &hint);
struct DiscImage {uint64_t length=0;std::function<std::vector<uint8_t>(uint64_t,size_t)> read;};
DiscImage openCsoImage(const std::filesystem::path&);
} // namespace ad
