// HttpServer 负责解析HTTP头部，并允许协议层注册特定的路径处理器
#ifndef OMNISTREAM_CORE_HTTPSERVER_H
#define OMNISTREAM_CORE_HTTPSERVER_H

#include "TcpServer.h"
#include <map>
#include <string>
#include <functional>

namespace OmniStream {
namespace Core {
// 定义 HTTP 请求处理器：参数（URL，Body），返回值为（Response Body）
using HttpHandler = std::function<std::string(const std::string&, const std::string&)>;

class HttpServer {
public:
    HttpServer(EventLoop* mainloop, const std::string& ip, int port, int threads);

    // 注册路径处理器，例如 "/onvif/device_service"
    void RegisterHandler(const std::string& path, HttpHandler handler);

    void Start();

private:
    void OnNewConnection(int fd, EventLoop* loop);
    void HandleHttpRequest(int fd, const std::string& data);

    std::unique_ptr<TcpServer> mTcpServer;
    std::map<std::string, HttpHandler> mHandlers;
};

}
}

#endif
