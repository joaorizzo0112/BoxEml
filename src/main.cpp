#include "app.hpp"
#include "firmware.hpp"
#include "loading.hpp"
#include "session_guard.hpp"
#include "imgui/backends/imgui_impl_sdl2.h"
#include "imgui/backends/imgui_impl_sdlrenderer2.h"
#include <chrono>
#include <iostream>
#include <cstdio>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <SDL_syswm.h>
#endif
namespace {
using namespace ad;
#ifdef _WIN32
HANDLE crashFile=INVALID_HANDLE_VALUE;
LONG WINAPI finalException(EXCEPTION_POINTERS* exception){
    if(crashFile!=INVALID_HANDLE_VALUE&&exception&&exception->ExceptionRecord){
        const auto* record=exception->ExceptionRecord;MEMORY_BASIC_INFORMATION info{};
        char line[512];wchar_t module[2048]{};char utf8Module[4096]{};
        DWORD written=0;void* base=nullptr;
        if(VirtualQuery(record->ExceptionAddress,&info,sizeof(info))&&info.State==MEM_COMMIT){base=info.AllocationBase;if(base&&info.Type==MEM_IMAGE)GetModuleFileNameW(static_cast<HMODULE>(base),module,2048);}
        if(module[0])WideCharToMultiByte(CP_UTF8,0,module,-1,utf8Module,sizeof(utf8Module),nullptr,nullptr);
        else lstrcpyA(utf8Module,"Modulo sem imagem identificavel (JIT ou endereco invalido).");
        int n=snprintf(line,sizeof(line),"\r\nFalha nativa final: 0x%08lX; endereco=%p; base=%p; deslocamento=0x%llX\r\n",record->ExceptionCode,record->ExceptionAddress,base,static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(record->ExceptionAddress)-reinterpret_cast<uintptr_t>(base)));
        if(n>0)WriteFile(crashFile,line,DWORD(std::min(n,int(sizeof(line)-1))),&written,nullptr);
        WriteFile(crashFile,utf8Module,DWORD(lstrlenA(utf8Module)),&written,nullptr);
        if(record->ExceptionCode==EXCEPTION_ACCESS_VIOLATION&&record->NumberParameters>=2){
            n=snprintf(line,sizeof(line),"\r\nOperacao=%llu; endereco acessado=%p\r\n",static_cast<unsigned long long>(record->ExceptionInformation[0]),reinterpret_cast<void*>(record->ExceptionInformation[1]));
            if(n>0)WriteFile(crashFile,line,DWORD(std::min(n,int(sizeof(line)-1))),&written,nullptr);
        }
        FlushFileBuffers(crashFile);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}
struct CrashDetails{
    LPTOP_LEVEL_EXCEPTION_FILTER previous=nullptr;
    explicit CrashDetails(const fs::path& data){
        fs::create_directories(data/"logs");
        crashFile=CreateFileW((data/"logs/nucleo-falha.log").c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        previous=SetUnhandledExceptionFilter(finalException);
        SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
    }
    ~CrashDetails(){SetUnhandledExceptionFilter(previous);if(crashFile!=INVALID_HANDLE_VALUE)CloseHandle(crashFile);crashFile=INVALID_HANDLE_VALUE;}
};
LONG CALLBACK handleThreadName(EXCEPTION_POINTERS* exception){
    const auto* record=exception->ExceptionRecord;
    if(record->ExceptionCode==0x406D1388 &&
       !(record->ExceptionFlags & EXCEPTION_NONCONTINUABLE) &&
       record->NumberParameters>=3 &&
       static_cast<DWORD>(record->ExceptionInformation[0])==0x1000)
        return EXCEPTION_CONTINUE_EXECUTION;
    return EXCEPTION_CONTINUE_SEARCH;
}
struct ThreadNameHandler {
    PVOID registration=AddVectoredExceptionHandler(1,handleThreadName);
    ThreadNameHandler(){
        if(!registration)throw Error("Não foi possível preparar a compatibilidade dos núcleos Windows.");
    }
    ~ThreadNameHandler(){if(registration)RemoveVectoredExceptionHandler(registration);}
};
#endif
void present(SDL_Renderer* r,SDL_Texture* primer){
    ImGui::Render();auto* d=ImGui::GetDrawData();SDL_RenderSetScale(r,d->FramebufferScale.x,d->FramebufferScale.y);
    SDL_SetRenderDrawColor(r,10,20,36,255);SDL_RenderClear(r);
    // Texture uploads can disturb the OpenGL backend binding cache. Establish
    // a known different texture before ImGui binds its first atlas texture.
    SDL_Rect pixel{0,0,1,1};if(primer)SDL_RenderCopy(r,primer,nullptr,&pixel);
    ImGui_ImplSDLRenderer2_RenderDrawData(d,r);SDL_RenderPresent(r);
}
void newFrame(App* app=nullptr){ImGui_ImplSDLRenderer2_NewFrame();ImGui_ImplSDL2_NewFrame();if(app)app->prepareNavigation();ImGui::NewFrame();}
fs::path defaultData(){
    char* d=SDL_GetPrefPath("Rizzo","BoxEml");if(!d)throw Error("Pasta de dados indisponível.");
    auto fresh=path(d).lexically_normal();SDL_free(d);if(fresh.filename().empty())fresh=fresh.parent_path();
    auto legacy=fresh.parent_path()/"AdvanceDesktop";
    return fs::is_regular_file(legacy/"library.json")&&!fs::is_regular_file(fresh/"library.json")?legacy:fresh;
}
struct WindowClose {};
int session(const fs::path& data,const fs::path& base,const std::string& game,const std::string& system,bool recovery){
#ifdef _WIN32
    CrashDetails crashDetails(data);
#endif
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS,"permonitorv2");SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"0");
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMECONTROLLER|SDL_INIT_TIMER))throw Error(SDL_GetError());
    auto* w=SDL_CreateWindow("Box Emulator",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,1120,820,SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI);
    if(!w)throw Error(SDL_GetError());SDL_SetWindowMinimumSize(w,800,600);
#ifdef _WIN32
    SDL_SysWMinfo wm{};SDL_VERSION(&wm.version);
    if(SDL_GetWindowWMInfo(w,&wm)&&wm.subsystem==SDL_SYSWM_WINDOWS){
        if(auto lib=LoadLibraryW(L"dwmapi.dll")){
            auto fn=reinterpret_cast<HRESULT(WINAPI*)(HWND,DWORD,LPCVOID,DWORD)>(GetProcAddress(lib,"DwmSetWindowAttribute"));
            if(fn){BOOL dark=TRUE;fn(wm.info.win.window,20,&dark,sizeof(dark));}FreeLibrary(lib);
        }
    }
#endif
    auto* renderer=SDL_CreateRenderer(w,-1,SDL_RENDERER_ACCELERATED);
    if(!renderer)renderer=SDL_CreateRenderer(w,-1,SDL_RENDERER_SOFTWARE);
    if(!renderer)throw Error(SDL_GetError());
    ImGui::CreateContext();ImGui::GetIO().IniFilename=nullptr;ImGui::GetIO().LogFilename=nullptr;
    ImGui_ImplSDL2_InitForSDLRenderer(w,renderer);ImGui_ImplSDLRenderer2_Init(renderer);
    auto* logo=loadLogo(renderer,w,base/"assets/BoxEml.png");
    auto* f=ImGui::GetIO().Fonts->AddFontFromFileTTF(utf8(base/"assets/Inter.ttf").c_str(),25);
    if(!f)f=ImGui::GetIO().Fonts->AddFontDefault();
    auto close=[&](const SDL_Event& e){return e.type==SDL_QUIT||(e.type==SDL_WINDOWEVENT&&e.window.event==SDL_WINDOWEVENT_CLOSE&&e.window.windowID==SDL_GetWindowID(w));};
    auto splash=[&](int step,const char* label){
        SDL_Event e;while(SDL_PollEvent(&e)){ImGui_ImplSDL2_ProcessEvent(&e);if(close(e))throw WindowClose{};if(e.type==SDL_DROPFILE)SDL_free(e.drop.file);}
        newFrame();drawBootScreen(logo,f,label,step,4);present(renderer,logo);
    };
    try{
        splash(0,"Abrindo a biblioteca");Store store(data);
        splash(1,"Identificando os arquivos de sistema");discoverParts(store,store.systemDir);
        splash(2,"Carregando o núcleo inicial");Core core(store,base/"cores");
        splash(3,"Conectando os controles");App app(store,core,w,renderer,base);
        ImGui_ImplSDLRenderer2_DestroyFontsTexture();
        splash(4,"Biblioteca pronta");
        if(recovery)app.showRecovery();
        else if(!game.empty()){try{app.importInitial(path(game),system);}catch(const std::exception& e){app.notify(e.what(),true);}}
        auto last=std::chrono::steady_clock::now();
        double refreshClock=2,targetInterval=1./60,sleepFraction=0;
        while(!app.quit){
            auto now=std::chrono::steady_clock::now();double dt=std::chrono::duration<double>(now-last).count();last=now;
            SDL_Event ev;while(SDL_PollEvent(&ev)){ImGui_ImplSDL2_ProcessEvent(&ev);if(close(ev))app.quit=true;else app.event(ev);}
            if(app.quit)break;
            newFrame(&app);
            auto drawBegin=std::chrono::steady_clock::now();
            try{app.update(dt);drawBegin=std::chrono::steady_clock::now();app.draw();}catch(const std::exception& e){app.notify(e.what(),true);app.paused=true;}
            present(renderer,logo);
            app.recordPresentation(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-drawBegin).count());
            refreshClock+=dt;
            if(refreshClock>=2){
                SDL_DisplayMode mode{};int display=SDL_GetWindowDisplayIndex(w);
                targetInterval=SDL_GetCurrentDisplayMode(display,&mode)==0&&mode.refresh_rate>0?1./std::clamp(mode.refresh_rate,60,240):1./60;
                refreshClock=0;
            }
            auto spent=std::chrono::duration<double>(std::chrono::steady_clock::now()-now).count();
            if(spent<targetInterval){double delay=(targetInterval-spent)*1000+sleepFraction;auto ms=Uint32(delay);sleepFraction=delay-ms;SDL_Delay(ms);}else sleepFraction=0;
        }
        app.shutdown();clearCore(store);
    }catch(const WindowClose&){}
    SDL_DestroyTexture(logo);ImGui_ImplSDLRenderer2_Shutdown();ImGui_ImplSDL2_Shutdown();ImGui::DestroyContext();
    SDL_DestroyRenderer(renderer);SDL_DestroyWindow(w);SDL_Quit();return 0;
}
}
int main(int argc,char** argv){
    using namespace ad;SDL_SetMainReady();
    try{
        std::vector<std::string> args;
#ifdef _WIN32
        int n=0;auto wide=CommandLineToArgvW(GetCommandLineW(),&n);if(!wide)throw Error("Falha ao ler os argumentos do aplicativo.");
        for(int i=1;i<n;++i)args.push_back(fs::path(wide[i]).u8string());LocalFree(wide);
        std::wstring buf(32768,0);auto len=GetModuleFileNameW(nullptr,buf.data(),DWORD(buf.size()));if(!len||len>=buf.size())throw Error("Caminho do executável indisponível.");
        buf.resize(len);auto exe=fs::path(buf);
#else
        for(int i=1;i<argc;++i)args.emplace_back(argv[i]);
        std::error_code ec;auto exe=fs::read_symlink("/proc/self/exe",ec);if(ec)exe=fs::absolute(path(argv[0]));
#endif
        fs::path data,base=exe.parent_path();bool worker=false,recovery=false;std::string game,system;
        for(size_t i=0;i<args.size();++i){
            if(args[i]=="--sessao-boxeml")worker=true;else if(args[i]=="--recuperar-biblioteca")recovery=true;
            else if(args[i]=="--data"&&i+1<args.size())data=path(args[++i]);
            else if(args[i]=="--base"&&i+1<args.size())base=path(args[++i]);
            else if(args[i]=="--rom"&&i+1<args.size())game=args[++i];
            else if(args[i]=="--system"&&i+1<args.size())system=args[++i];
        }
        if(data.empty())data=defaultData();
        if(worker){
#ifdef _WIN32
            ThreadNameHandler threadNames;
            fs::create_directories(data/"logs");
            auto errors=data/"logs"/"nucleo-stderr.log";
            if(_wfreopen(errors.c_str(),L"wb",stderr))setvbuf(stderr,nullptr,_IONBF,0);
#endif
            return session(data,base,game,system,recovery);
        }
#ifdef _WIN32
        HANDLE instance=CreateMutexW(nullptr,FALSE,L"Local\\Rizzo.AdvanceDesktop.v1");
        if(instance&&GetLastError()==ERROR_ALREADY_EXISTS){CloseHandle(instance);SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION,"Box Emulator","O BoxEml já está aberto.",nullptr);return 0;}
#endif
        auto status=supervise(exe,data,args);
#ifdef _WIN32
        if(instance)CloseHandle(instance);
#endif
        return status;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"Box Emulator",e.what(),nullptr);return 1;}
}
