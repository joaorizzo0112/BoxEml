#include "gl_video.hpp"
#include "storage.hpp"
#include "session_guard.hpp"
#include <SDL_opengl.h>
#include <algorithm>
namespace ad {
thread_local GlVideo* GlVideo::running = nullptr;

struct GlVideo::Impl {
    GLuint fbo=0, texture=0, depth=0;
    unsigned width=0, height=0;
    std::vector<uint32_t> readback;
    bool readErrorLogged=false;
    PFNGLGENFRAMEBUFFERSPROC GenFramebuffers;
    PFNGLBINDFRAMEBUFFERPROC BindFramebuffer;
    PFNGLFRAMEBUFFERTEXTURE2DPROC FramebufferTexture2D;
    PFNGLCHECKFRAMEBUFFERSTATUSPROC CheckFramebufferStatus;
    PFNGLGENRENDERBUFFERSPROC GenRenderbuffers;
    PFNGLBINDRENDERBUFFERPROC BindRenderbuffer;
    PFNGLRENDERBUFFERSTORAGEPROC RenderbufferStorage;
    PFNGLFRAMEBUFFERRENDERBUFFERPROC FramebufferRenderbuffer;
    PFNGLBINDBUFFERPROC BindBuffer;
    decltype(&glGenTextures) GenTextures;
    decltype(&glBindTexture) BindTexture;
    decltype(&glTexImage2D) TexImage2D;
    decltype(&glTexParameteri) TexParameteri;
    decltype(&glViewport) Viewport;
    decltype(&glGetIntegerv) GetIntegerv;
    decltype(&glPixelStorei) PixelStorei;
    decltype(&glReadPixels) ReadPixels;
    decltype(&glReadBuffer) ReadBuffer;
    decltype(&glGetError) GetError;
    Impl() {
#define LOAD(name) name = reinterpret_cast<decltype(name)>(SDL_GL_GetProcAddress("gl" #name)); if (!name) throw GraphicsError("Função OpenGL ausente: gl" #name);
        LOAD(GenFramebuffers) LOAD(BindFramebuffer) LOAD(FramebufferTexture2D) LOAD(CheckFramebufferStatus)
        LOAD(GenRenderbuffers) LOAD(BindRenderbuffer) LOAD(RenderbufferStorage) LOAD(FramebufferRenderbuffer)
        LOAD(GenTextures) LOAD(BindTexture) LOAD(TexImage2D) LOAD(TexParameteri) LOAD(Viewport)
        LOAD(GetIntegerv) LOAD(PixelStorei) LOAD(ReadPixels) LOAD(ReadBuffer) LOAD(GetError) LOAD(BindBuffer)
#undef LOAD
    }
};

GlVideo::GlVideo() = default;
GlVideo::~GlVideo() { close(); }
GlVideo::Scope::Scope(const GlVideo& gl)
    : previousWindow(SDL_GL_GetCurrentWindow()), previousContext(SDL_GL_GetCurrentContext()) {
    if (gl.context && previousContext != gl.context && SDL_GL_MakeCurrent(gl.surface,gl.context))
        throw GraphicsError("Falha ao ativar o contexto OpenGL: "+std::string(SDL_GetError()));
}
GlVideo::Scope::~Scope() {
    if (SDL_GL_GetCurrentContext()!=previousContext) SDL_GL_MakeCurrent(previousWindow,previousContext);
}
uintptr_t GlVideo::framebuffer() { return running && running->api ? running->api->fbo : 0; }
void APIENTRY GlVideo::integerQuery(GLenum name,GLint* value){
    // A zero format count makes the core compile shaders from source instead
    // of reading/writing driver-specific program binaries. Scope: PS2 only.
    if(running&&running->isolateProgramBinaries&&name==GL_NUM_PROGRAM_BINARY_FORMATS){if(value)*value=0;return;}
    auto actual=reinterpret_cast<decltype(&glGetIntegerv)>(SDL_GL_GetProcAddress("glGetIntegerv"));
    if(actual)actual(name,value);
}
retro_proc_address_t GlVideo::procedure(const char* name) {
    if(running&&running->isolateProgramBinaries&&name&&std::string(name)=="glGetIntegerv")
        return reinterpret_cast<retro_proc_address_t>(&integerQuery);
    return reinterpret_cast<retro_proc_address_t>(SDL_GL_GetProcAddress(name));
}
bool GlVideo::negotiate(retro_hw_render_callback& req) {
    if (req.context_type != RETRO_HW_CONTEXT_OPENGL_CORE && req.context_type != RETRO_HW_CONTEXT_OPENGL) return false;
    req.get_current_framebuffer=framebuffer;
    req.get_proc_address=procedure;
    request=req;
    return true;
}
void GlVideo::createContext(bool coreProfile,unsigned major,unsigned minor) {
    if(context)return;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,coreProfile?SDL_GL_CONTEXT_PROFILE_CORE:SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,int(major));
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,int(minor));
    SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT,0);
    surface=SDL_CreateWindow("BoxEml GPU",0,0,64,64,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);
    if(surface)context=SDL_GL_CreateContext(surface);
    SDL_GL_ResetAttributes();
    if(!context){
        auto error=std::string(SDL_GetError());
        if(surface)SDL_DestroyWindow(surface);
        surface=nullptr;
        throw GraphicsError("Não foi possível iniciar OpenGL "+std::to_string(major)+"."+std::to_string(minor)+". Verifique o driver de vídeo. "+error);
    }
}
void GlVideo::prepareOpenGL(unsigned major,unsigned minor) {
    Scope restore(*this);
    createContext(true,major,minor);
    auto getString=reinterpret_cast<decltype(&glGetString)>(SDL_GL_GetProcAddress("glGetString"));
    if(!getString || !getString(GL_VERSION))throw GraphicsError("O driver não disponibilizou um contexto OpenGL válido.");
    auto getInteger=reinterpret_cast<decltype(&glGetIntegerv)>(SDL_GL_GetProcAddress("glGetIntegerv"));
    GLint actualMajor=0,actualMinor=0;
    if(getInteger){getInteger(GL_MAJOR_VERSION,&actualMajor);getInteger(GL_MINOR_VERSION,&actualMinor);}
    if(actualMajor<int(major)||(actualMajor==int(major)&&actualMinor<int(minor)))
        throw GraphicsError("Este núcleo precisa de OpenGL "+std::to_string(major)+"."+std::to_string(minor)+". O driver criou "+std::to_string(actualMajor)+"."+std::to_string(actualMinor)+".");
    logCore("Contexto OpenGL validado: "+std::string(reinterpret_cast<const char*>(getString(GL_VERSION))));
    for(auto field:{std::pair{GL_VENDOR,"Fabricante GPU: "},std::pair{GL_RENDERER,"Renderizador GPU: "}}){
        auto text=getString(field.first);if(text)logCore(std::string(field.second)+reinterpret_cast<const char*>(text));
    }
}
void GlVideo::initialize(unsigned w, unsigned h) {
    if (!request.context_reset) return;
    Scope restore(*this);
    createContext(request.context_type==RETRO_HW_CONTEXT_OPENGL_CORE,
                  request.version_major?request.version_major:3,
                  request.version_major?request.version_minor:3);
    if(SDL_GL_MakeCurrent(surface,context))throw GraphicsError(SDL_GetError());
    api=std::make_unique<Impl>();
    auto& gl=*api;
    gl.width=std::clamp(w,1u,4096u); gl.height=std::clamp(h,1u,4096u);
    gl.GenTextures(1,&gl.texture); gl.BindTexture(GL_TEXTURE_2D,gl.texture);
    gl.TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    gl.TexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    gl.TexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,gl.width,gl.height,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
    gl.GenFramebuffers(1,&gl.fbo); gl.BindFramebuffer(GL_FRAMEBUFFER,gl.fbo);
    gl.FramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,gl.texture,0);
    if (request.depth || request.stencil) {
        gl.GenRenderbuffers(1,&gl.depth); gl.BindRenderbuffer(GL_RENDERBUFFER,gl.depth);
        gl.RenderbufferStorage(GL_RENDERBUFFER,request.stencil?GL_DEPTH24_STENCIL8:GL_DEPTH_COMPONENT24,gl.width,gl.height);
        gl.FramebufferRenderbuffer(GL_FRAMEBUFFER,request.stencil?GL_DEPTH_STENCIL_ATTACHMENT:GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,gl.depth);
    }
    if (gl.CheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) throw GraphicsError("Não foi possível criar a superfície do jogo.");
    running=this;
    logCore("Inicializando o renderizador do núcleo no contexto dedicado.");
    request.context_reset(); resetCalled=true;
    logCore("Renderizador do núcleo inicializado.");
}
void GlVideo::beginFrame() {
    if (!api) return;
    running=this;
    // Cores cache their framebuffer bindings across retro_run calls.
    // The host only changes the read binding, temporarily, when copying a frame.
}
bool GlVideo::read(unsigned w,unsigned h,std::vector<uint32_t>& pixels) {
    if (!api || !w || !h || w>api->width || h>api->height) return false;
    auto& gl=*api;
    GLint previousRead=0, pbo=0, alignment=4, length=0, skipRows=0, skipPixels=0;
    gl.GetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&previousRead);
    gl.GetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING,&pbo);
    gl.GetIntegerv(GL_PACK_ALIGNMENT,&alignment);
    gl.GetIntegerv(GL_PACK_ROW_LENGTH,&length);
    gl.GetIntegerv(GL_PACK_SKIP_ROWS,&skipRows);
    gl.GetIntegerv(GL_PACK_SKIP_PIXELS,&skipPixels);
    for(unsigned n=0;n<16 && gl.GetError()!=GL_NO_ERROR;++n){}
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER,gl.fbo);
    GLint readBuffer=0;
    gl.GetIntegerv(GL_READ_BUFFER,&readBuffer);
    gl.ReadBuffer(GL_COLOR_ATTACHMENT0);
    gl.BindBuffer(GL_PIXEL_PACK_BUFFER,0);
    gl.PixelStorei(GL_PACK_ALIGNMENT,4); gl.PixelStorei(GL_PACK_ROW_LENGTH,0);
    gl.PixelStorei(GL_PACK_SKIP_ROWS,0); gl.PixelStorei(GL_PACK_SKIP_PIXELS,0);
    gl.readback.resize(size_t(w)*h);
    gl.ReadPixels(0,0,w,h,GL_BGRA,GL_UNSIGNED_BYTE,gl.readback.data());
    auto error=gl.GetError();
    gl.ReadBuffer(readBuffer);
    gl.PixelStorei(GL_PACK_ALIGNMENT,alignment); gl.PixelStorei(GL_PACK_ROW_LENGTH,length);
    gl.PixelStorei(GL_PACK_SKIP_ROWS,skipRows); gl.PixelStorei(GL_PACK_SKIP_PIXELS,skipPixels);
    gl.BindBuffer(GL_PIXEL_PACK_BUFFER,pbo); gl.BindFramebuffer(GL_READ_FRAMEBUFFER,previousRead);
    if(error!=GL_NO_ERROR){
        if(!gl.readErrorLogged)logCore("Falha de leitura OpenGL "+std::to_string(error)+". Último quadro válido mantido.");
        gl.readErrorLogged=true;
        return false;
    }
    gl.readErrorLogged=false;
    pixels.swap(gl.readback);
    if (request.bottom_left_origin){
        for(unsigned y=0;y<h/2;++y){
            auto* top=pixels.data()+size_t(y)*w;auto* bottom=pixels.data()+size_t(h-y-1)*w;
            for(unsigned x=0;x<w;++x){auto value=top[x];top[x]=bottom[x]|0xff000000;bottom[x]=value|0xff000000;}
        }
        if(h%2)for(unsigned x=0;x<w;++x)pixels[size_t(h/2)*w+x]|=0xff000000;
    }else for(auto& pixel:pixels)pixel|=0xff000000;
    return true;
}
void GlVideo::notifyDestroy() {
    if(resetCalled&&request.context_destroy)request.context_destroy();
    resetCalled=false;
}
void GlVideo::close() {
    SDL_Window* previousWindow=SDL_GL_GetCurrentWindow();
    auto previous=SDL_GL_GetCurrentContext();
    if (context) {
        SDL_GL_MakeCurrent(surface,context);
        notifyDestroy();
        if (previous && previous!=context) SDL_GL_MakeCurrent(previousWindow,previous);
        SDL_GL_DeleteContext(context);
    }
    if (surface) SDL_DestroyWindow(surface);
    context=nullptr; surface=nullptr; api.reset(); resetCalled=false; request={};isolateProgramBinaries=false;
    if (running==this) running=nullptr;
}
}
