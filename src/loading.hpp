#pragma once
#include <SDL.h>
#include "imgui/imgui.h"
#include "storage.hpp"
namespace ad {
SDL_Texture* loadLogo(SDL_Renderer*,SDL_Window*,const fs::path&);
void drawBootScreen(SDL_Texture* logo,ImFont* font,const char* status,int done,int total);
}
