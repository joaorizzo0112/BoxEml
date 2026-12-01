#include "experience.hpp"
namespace ad {
ExperiencePreferences readExperience(const fs::path& root){auto j=readJson(root/"experience.json",json::object());return {j.value("tvMode",false),j.value("vsync",false)};}
}
