#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "network.hpp"
#include "version.hpp"
#include <algorithm>
#include <cstdlib>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#include <wincrypt.h>
#else
#include <curl/curl.h>
#endif
namespace ad {
namespace {
constexpr size_t maximumResponse=8*1024*1024;
bool permitted(const std::string& url) {
    if(url.rfind("https://",0)!=0)return false;
    auto host=url.substr(8,url.find_first_of("/?#",8)-8);
    return host=="retroachievements.org"||host=="www.retroachievements.org"||host=="media.retroachievements.org"||host=="i.retroachievements.org";
}
}
HttpResponse httpsRequest(const HttpRequest& request) {
    HttpResponse response;
    if(!permitted(request.url)){response.error="Endereço de serviço inválido.";return response;}
#ifdef _WIN32
    struct Handle {HINTERNET h=nullptr;~Handle(){if(h)WinHttpCloseHandle(h);}};
    auto wide=path(request.url).wstring();URL_COMPONENTS u{};u.dwStructSize=sizeof(u);u.dwHostNameLength=u.dwUrlPathLength=u.dwExtraInfoLength=DWORD(-1);
    if(!WinHttpCrackUrl(wide.c_str(),0,0,&u)){response.error="Endereço inválido.";return response;}
    std::wstring host(u.lpszHostName,u.dwHostNameLength),resource(u.lpszUrlPath,u.dwUrlPathLength);if(u.dwExtraInfoLength)resource.append(u.lpszExtraInfo,u.dwExtraInfoLength);
    Handle session{WinHttpOpen(L"BoxEml/" BOXEML_VERSION_W L" (Windows) rcheevos/12.5",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0)};
    if(!session.h){response.error="Não foi possível iniciar a conexão HTTPS.";return response;}
    WinHttpSetTimeouts(session.h,4000,5000,8000,8000);
    Handle connection{WinHttpConnect(session.h,host.c_str(),u.nPort,0)};
    if(!connection.h){response.error="Não foi possível conectar ao RetroAchievements.";return response;}
    Handle req{WinHttpOpenRequest(connection.h,request.isPost?L"POST":L"GET",resource.c_str(),nullptr,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE)};
    if(!req.h){response.error="Falha na solicitação HTTPS.";return response;}
    DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;WinHttpSetOption(req.h,WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy));
    const wchar_t* headers=L"Content-Type: application/x-www-form-urlencoded\r\n";
    if(!WinHttpSendRequest(req.h,request.isPost?headers:WINHTTP_NO_ADDITIONAL_HEADERS,request.isPost?DWORD(-1):0,request.isPost?(void*)request.post.data():WINHTTP_NO_REQUEST_DATA,DWORD(request.post.size()),DWORD(request.post.size()),0)||!WinHttpReceiveResponse(req.h,nullptr)){
        response.error="Conexão HTTPS indisponível. Verifique a internet e tente novamente.";return response;
    }
    DWORD status=0,length=sizeof(status);WinHttpQueryHeaders(req.h,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,WINHTTP_HEADER_NAME_BY_INDEX,&status,&length,WINHTTP_NO_HEADER_INDEX);response.status=int(status);
    for(;;){char chunk[16384];DWORD n=0;if(!WinHttpReadData(req.h,chunk,sizeof(chunk),&n)){response.status=0;response.error="A conexão foi interrompida.";break;}if(!n)break;
        if(response.body.size()+n>maximumResponse){response.status=0;response.error="Resposta maior que o limite.";break;}response.body.append(chunk,n);}
#else
    static const int init=[] {return curl_global_init(CURL_GLOBAL_DEFAULT);}();(void)init;
    auto curl=curl_easy_init();if(!curl){response.error="HTTPS indisponível.";return response;}
    curl_easy_setopt(curl,CURLOPT_URL,request.url.c_str());curl_easy_setopt(curl,CURLOPT_USERAGENT,BOXEML_VERSION_STRING " (Linux) rcheevos/12.5");
    curl_easy_setopt(curl,CURLOPT_CONNECTTIMEOUT,5L);curl_easy_setopt(curl,CURLOPT_TIMEOUT,12L);curl_easy_setopt(curl,CURLOPT_NOSIGNAL,1L);
    if(auto certificates=std::getenv("SSL_CERT_FILE"))if(fs::is_regular_file(path(certificates)))curl_easy_setopt(curl,CURLOPT_CAINFO,certificates);
    curl_easy_setopt(curl,CURLOPT_FOLLOWLOCATION,0L); // Do not forward tokens to redirects.
    if(request.isPost){curl_easy_setopt(curl,CURLOPT_POSTFIELDS,request.post.c_str());curl_easy_setopt(curl,CURLOPT_POSTFIELDSIZE,long(request.post.size()));}
    curl_easy_setopt(curl,CURLOPT_WRITEDATA,&response.body);
    curl_easy_setopt(curl,CURLOPT_WRITEFUNCTION,+[](char* p,size_t size,size_t count,void* data)->size_t {auto& b=*static_cast<std::string*>(data);size_t n=size*count;if(n>maximumResponse-b.size())return 0;b.append(p,n);return n;});
    auto result=curl_easy_perform(curl);long status=0;curl_easy_getinfo(curl,CURLINFO_RESPONSE_CODE,&status);curl_easy_cleanup(curl);
    if(result==CURLE_OK)response.status=int(status);else response.error="Conexão HTTPS indisponível. Verifique a internet e tente novamente.";
#endif
    return response;
}
HttpQueue::HttpQueue(HttpTransport t):transport(std::move(t)),worker([this]{run();}){}
HttpQueue::~HttpQueue(){shutdown();}
void HttpQueue::send(HttpRequest r,std::function<void(HttpResponse)> cb) {
    {std::lock_guard<std::mutex> lock(mutex);if(!closing&&work.size()<128){work.push_back({std::move(r),std::move(cb)});wake.notify_one();return;}}
    cb({0,"","Solicitação cancelada."});
}
void HttpQueue::run(){
    for(;;){Work next;
        {std::unique_lock<std::mutex> lock(mutex);wake.wait(lock,[&]{return closing||!work.empty();});if(closing)break;next=std::move(work.front());work.pop_front();}
        HttpResponse response;try{response=transport(next.request);}catch(...){response.error="Falha de conexão.";}
        std::fill(next.request.post.begin(),next.request.post.end(),'\0');
        {std::lock_guard<std::mutex> lock(mutex);done.push_back({std::move(response),std::move(next.callback)});}
    }
}
void HttpQueue::poll(){std::deque<Done> ready;{std::lock_guard<std::mutex> lock(mutex);ready.swap(done);}for(auto& d:ready)d.callback(std::move(d.response));}
void HttpQueue::shutdown(){
    {std::lock_guard<std::mutex> lock(mutex);closing=true;}wake.notify_one();if(worker.joinable())worker.join();
    std::deque<Work> canceled;{std::lock_guard<std::mutex> lock(mutex);canceled.swap(work);}
    for(auto& w:canceled)w.callback({0,"","Solicitação cancelada."});poll();
}
void storeCredentials(const fs::path& file,const json& credentials){
#ifdef _WIN32
    auto text=credentials.dump();DATA_BLOB in{DWORD(text.size()),reinterpret_cast<BYTE*>(text.data())},out{};
    if(!CryptProtectData(&in,L"Box Emulator RetroAchievements",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out)){SecureZeroMemory(text.data(),text.size());throw Error("Não foi possível proteger a sessão no Windows.");}
    SecureZeroMemory(text.data(),text.size());try{atomicWrite(file,{out.pbData,out.pbData+out.cbData},false);}catch(...){SecureZeroMemory(out.pbData,out.cbData);LocalFree(out.pbData);throw;}
    SecureZeroMemory(out.pbData,out.cbData);LocalFree(out.pbData);
#else
    (void)file;(void)credentials;throw Error("Lembrar sessão está disponível no pacote Windows. A sessão atual continua ativa.");
#endif
}
json loadCredentials(const fs::path& file){
#ifdef _WIN32
    if(!fs::exists(file))return json::object();auto b=readBytes(file,64*1024);DATA_BLOB in{DWORD(b.size()),b.data()},out{};
    if(!CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out))return json::object();
    auto result=json::parse(out.pbData,out.pbData+out.cbData,nullptr,false);SecureZeroMemory(out.pbData,out.cbData);LocalFree(out.pbData);return result.is_object()?result:json::object();
#else
    (void)file;return json::object();
#endif
}
}
