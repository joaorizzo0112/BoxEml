#include "session_guard.hpp"
#include "version.hpp"
#include <fstream>
#include <mutex>
#include <sstream>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#include <sys/wait.h>
#include <cerrno>
#endif
namespace ad {
namespace {
std::mutex gate;
std::ofstream trace;
size_t logBytes=0;
fs::path marker(const fs::path& root){return root/"logs"/"sessao.json";}
#ifdef _WIN32
std::wstring quoted(const std::wstring& arg){
    std::wstring out=L"\"";unsigned slash=0;
    for(wchar_t c:arg){
        if(c==L'\\'){++slash;continue;}
        if(c==L'\"'){out.append(2*slash+1,L'\\');out+=c;}
        else{out.append(slash,L'\\');out+=c;}
        slash=0;
    }
    out.append(2*slash,L'\\');return out+L"\"";
}
#endif
unsigned runProcess(const fs::path& exe,std::vector<std::string> args){
#ifdef _WIN32
    std::wstring command=quoted(exe.wstring());
    for(const auto& a:args)command+=L" "+quoted(path(a).wstring());
    STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
    if(!CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi))
        throw Error("Falha ao iniciar o BoxEml. Código Windows "+std::to_string(GetLastError()));
    CloseHandle(pi.hThread);WaitForSingleObject(pi.hProcess,INFINITE);
    DWORD code=1;GetExitCodeProcess(pi.hProcess,&code);CloseHandle(pi.hProcess);return code;
#else
    args.insert(args.begin(),exe.u8string());std::vector<char*> argv;
    for(auto& a:args)argv.push_back(a.data());
    argv.push_back(nullptr);
    auto pid=fork();if(pid<0)throw Error("Falha ao criar a sessão do BoxEml.");
    if(pid==0){execv(exe.c_str(),argv.data());_exit(127);}
    int status=0;while(waitpid(pid,&status,0)<0){if(errno!=EINTR)throw Error("Falha ao acompanhar a sessão.");}
    return WIFEXITED(status)?WEXITSTATUS(status):128+WTERMSIG(status);
#endif
}
}
void logCore(const std::string& line){
    std::lock_guard<std::mutex> lock(gate);
    if(trace.is_open()&&logBytes<2*1024*1024){trace<<line;if(line.empty()||line.back()!='\n')trace<<'\n';trace.flush();logBytes+=line.size()+1;}
}
void closeCoreLog(){std::lock_guard<std::mutex> lock(gate);if(trace.is_open())trace.close();}
void markCore(const Store& store,const Game& game,const char* stage){
    auto dir=store.root/"logs";fs::create_directories(dir);
    {std::lock_guard<std::mutex> lock(gate);
      if(!trace.is_open()){trace.open(dir/"nucleo.log",std::ios::trunc);trace<<"Box Emulator "<<BOXEML_VERSION<<"\n";logBytes=0;}
    }
    atomicWrite(marker(store.root),[&]{
        auto msg=json{{"id",game.id},{"title",game.title},{"core",systemInfo(game.system).core},{"phase",stage}}.dump();
        return std::vector<uint8_t>(msg.begin(),msg.end());}(),false);
    logCore(game.title+" · "+stage);
}
void clearCore(const Store& s){std::error_code ignored;fs::remove(marker(s.root),ignored);closeCoreLog();}
std::string recoveryMessage(const fs::path& root){
    auto file=root/"logs"/"interrupcao.json";
    auto j=readJson(file,json::object());
    if(!j.contains("title"))return {};
    return j.value("title",std::string())+" foi interrompido em “"+j.value("phase",std::string())+"”. Núcleo "+j.value("core",std::string())+". Código "+j.value("exit",std::string())+". Detalhes em "+utf8(root/"logs"/"interrupcao.log")+".";
}
int supervise(const fs::path& exe,const fs::path& data,const std::vector<std::string>& args){
    std::error_code ec;bool recovery=fs::is_regular_file(marker(data),ec);
    auto record=[&](const std::string& code){
        auto j=readJson(marker(data),json::object());j["exit"]=code;
        writeJson(data/"logs/interrupcao.json",j);
        auto log=data/"logs/nucleo.log";
        if(fs::is_regular_file(log,ec))fs::copy_file(log,data/"logs/interrupcao.log",fs::copy_options::overwrite_existing,ec);
        auto crash=data/"logs/nucleo-falha.log";
        if(fs::is_regular_file(crash,ec)&&fs::file_size(crash,ec)>0){
            std::ifstream input(crash,std::ios::binary);std::ofstream output(data/"logs/interrupcao.log",std::ios::binary|std::ios::app);
            output<<"\nDiagnóstico da exceção nativa\n";char bytes[16384];input.read(bytes,sizeof(bytes));output.write(bytes,input.gcount());
        }
        auto errors=data/"logs/nucleo-stderr.log";
        if(fs::is_regular_file(errors,ec) && fs::file_size(errors,ec)>0){
            std::ifstream input(errors,std::ios::binary);
            std::ofstream output(data/"logs/interrupcao.log",std::ios::binary|std::ios::app);
            output<<"\nMensagens adicionais do núcleo\n";
            char buffer[4096];
            size_t left=2*1024*1024;
            while(left && input){
                auto n=std::min(left,sizeof(buffer));
                input.read(buffer,n);
                auto got=input.gcount();
                output.write(buffer,got);left-=static_cast<size_t>(got);
            }
        }
        fs::remove(marker(data),ec);
    };
    if(recovery)record("sessão interrompida");
    for(;;){
        auto child=args;child.push_back("--sessao-boxeml");
        if(recovery)child.push_back("--recuperar-biblioteca");
        auto code=runProcess(exe,std::move(child));
        if(!fs::is_regular_file(marker(data),ec))return static_cast<int>(code);
        std::ostringstream desc;desc<<"0x"<<std::hex<<std::uppercase<<code;record(desc.str());
        // A recovered session always starts in the library. A new marker means
        // the user deliberately opened a game again.
        recovery=true;
    }
}
}
