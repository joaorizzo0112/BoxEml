#include "graphics.hpp"
#include <algorithm>
namespace ad {
bool graphicsSupported(const std::string& system){
    return system=="nds"||system=="dsi"||system=="ps1"||system=="ps2"||system=="psp";
}
GraphicsOptions boundedGraphics(GraphicsOptions value,const std::string& system){
    value.preset=std::clamp(value.preset,0,3);
    value.resolution=std::clamp(value.resolution,1,system=="ps1"?2:system=="ps2"?3:4);
    value.anisotropic=std::clamp(value.anisotropic,0,4);
    value.textureFilter=std::clamp(value.textureFilter,0,2);
    value.deinterlace=std::clamp(value.deinterlace,0,3);
    if(system=="ps1")value.software=false;
    return value;
}
GraphicsOptions graphicsPreset(const std::string& system,int preset){
    GraphicsOptions value;
    value.enabled=true;value.preset=std::clamp(preset,0,2);
    value.software=(system=="nds"||system=="dsi")&&value.preset==0;
    if(value.preset){
        value.resolution=system=="ps1"?2:value.preset==1?2:system=="ps2"?3:4;
        if(system=="ps2")value.anisotropic=value.preset==1?2:3;
    }
    return value;
}
std::map<std::string,std::string> graphicsCoreOptions(const std::string& system,GraphicsOptions value,bool forceSoftware){
    if(!graphicsSupported(system)||!value.enabled)return {};
    value=boundedGraphics(value,system);
    bool software=value.software||forceSoftware;
    unsigned scale=software?1:value.resolution;
    if(system=="nds"||system=="dsi")
        return {{"melonds_render_mode",software?"software":"opengl"},{"melonds_opengl_resolution",std::to_string(scale)}};
    if(system=="ps1")
        return {{"pcsx_rearmed_neon_enhancement_enable",scale>1?"enabled":"disabled"},
                {"pcsx_rearmed_neon_enhancement_no_main","disabled"}};
    if(system=="psp"){
        const char* sizes[]={"480x272","960x544","1440x816","1920x1088"};
        return {{"ppsspp_backend",software?"none":"auto"},{"ppsspp_software_rendering",software?"enabled":"disabled"},{"ppsspp_internal_resolution",sizes[scale-1]}};
    }
    const char* resolutions[]={"1x Native (PS2)","2x Native (~720p)","3x Native (~1080p)","4x Native (~1440p/2K)"};
    const char* anisotropic[]={"disabled","2x","4x","8x","16x"};
    const char* filtering[]={"Nearest","Bilinear (PS2)","Bilinear (Forced excluding sprite)"};
    const char* deinterlace[]={"Automatic","Off","Blend TFF","Adaptive TFF"};
    return {{"pcsx2_renderer",software?"Software":"OpenGL"},{"pcsx2_upscale_multiplier",resolutions[scale-1]},
            {"pcsx2_anisotropic_filtering",anisotropic[value.anisotropic]},
            {"pcsx2_texture_filtering",filtering[value.textureFilter]},
            {"pcsx2_deinterlace_mode",deinterlace[value.deinterlace]}};
}
}
