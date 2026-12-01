#pragma once
#include <SDL.h>
#include <memory>
#include <stdexcept>
#include <vector>
#include "libretro.h"

namespace ad {
// Cores get a private GL context. SDL's UI renderer keeps its own device and state.
struct GraphicsError:std::runtime_error{using std::runtime_error::runtime_error;};
class GlVideo {
    struct Impl;
    std::unique_ptr<Impl> api;
    SDL_Window* surface = nullptr;
    SDL_GLContext context = nullptr;
    retro_hw_render_callback request{};
    bool resetCalled = false;
    bool isolateProgramBinaries = false;
public:
    GlVideo();
    ~GlVideo();
    class Scope {
        SDL_Window* previousWindow;
        SDL_GLContext previousContext;
    public:
        explicit Scope(const GlVideo&);
        ~Scope();
    };
    bool negotiate(retro_hw_render_callback&);
    void prepareOpenGL(unsigned major=3,unsigned minor=3);
    void isolateBinaryCache(bool value){isolateProgramBinaries=value;}
    void initialize(unsigned width, unsigned height);
    void notifyDestroy();
    void close();
    bool active() const { return context != nullptr; }
    void beginFrame();
    bool read(unsigned width, unsigned height, std::vector<uint32_t>& pixels);
private:
    void createContext(bool coreProfile,unsigned major,unsigned minor);
    static thread_local GlVideo* running;
    static uintptr_t framebuffer();
    static retro_proc_address_t procedure(const char*);
#ifdef _WIN32
    static void __stdcall integerQuery(unsigned,int*);
#else
    static void integerQuery(unsigned,int*);
#endif
};
}
