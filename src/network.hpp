#pragma once
#include "storage.hpp"
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
namespace ad {
struct HttpRequest { std::string url,post; bool isPost=false; };
struct HttpResponse { int status=0; std::string body,error; };
using HttpTransport=std::function<HttpResponse(const HttpRequest&)>;
HttpResponse httpsRequest(const HttpRequest& request);
class HttpQueue {
public:
    explicit HttpQueue(HttpTransport transport=httpsRequest);
    ~HttpQueue();
    void send(HttpRequest request,std::function<void(HttpResponse)> callback);
    void poll();
    void shutdown();
private:
    struct Work {HttpRequest request;std::function<void(HttpResponse)> callback;};
    struct Done {HttpResponse response;std::function<void(HttpResponse)> callback;};
    HttpTransport transport;std::mutex mutex;std::condition_variable wake;
    std::deque<Work> work;std::deque<Done> done;bool closing=false;
    std::thread worker;
    void run();
};
void storeCredentials(const fs::path& file,const json& credentials);
json loadCredentials(const fs::path& file);
}
