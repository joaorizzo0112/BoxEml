#pragma once
#include <map>
#include <string>
namespace ad {
struct GraphicsOptions {
    bool enabled=false, software=false;
    int preset=0, resolution=1, anisotropic=0, textureFilter=1, deinterlace=0;
};
bool graphicsSupported(const std::string& system);
GraphicsOptions graphicsPreset(const std::string& system,int preset);
GraphicsOptions boundedGraphics(GraphicsOptions value,const std::string& system);
std::map<std::string,std::string> graphicsCoreOptions(const std::string& system,GraphicsOptions value,bool forceSoftware=false);
}
