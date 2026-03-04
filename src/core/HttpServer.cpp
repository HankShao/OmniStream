// 实现简单的 HTTP 解析逻辑
#include "../common/Logger.h"
#include "HttpServer.h"
#include "../common/Logger.h"
#include <unistd.h>
#include <sstream>

namespace OmniStream {
namespace Core {
HttpServer::HttpServer(EventLoop* mainloop, const std::string& ip, int port, int threads) {
    mTcpServer = std::unique_ptr<TcpServer>(new TcpServer(mainloop, ip, port, threads));
    mTcpServer->SetNewConnCallback(std::bind(&HttpServer::OnNewConnection, this, std::placeholders::_1, std::placeholders::_2));
}

void HttpServer::RegisterHandler(const std::string& path, HttpHandler handler) {
    mHandlers[path] = handler;
}

void HttpServer::Start() {
    mTcpServer->Start();
}

void HttpServer::OnNewConnection(int fd, EventLoop* loop) {
    auto channel = std::make_shared<Channel>(loop, fd);
    channel->SetReadCallback([this, fd]() {
        char buff[4096];
        int n = read(fd, buff, sizeof(buff));
        if (n > 0) {
            HandleHttpRequest(fd, std::string(buff, n));
        }else{
            close(fd);
        }
    });
    channel->EnableReading();
    //待完善 Channel 的生命周期管理，此处简化处理
}

void HttpServer::HandleHttpRequest(int fd, const std::string& data) {
    std::istringstream iss(data);
    std::string  method, path, verison;
    iss >> method >> path >> verison;

    // 提取 Body（寻找 \r\n\r\n 之后的内容）
    size_t body_pos = data.find("\r\n\r\n");
    std::string body = (body_pos != std::string::npos)?data.substr(body_pos + 4) : "";

    std::string response_body;
    if (mHandlers.count(path)) {
        response_body = mHandlers[path](path, body);
    }else{
        response_body = "404 Not Found";
    }

    std::stringstream ss;
    ss << "HTTP/1.1 200 OK\r\n"
       << "Content-Type: application/soap+xml; charset=utf-8\r\n"
       << "Content-Length: " << response_body.length() << "\r\n"
       << "Connection: close\r\n\r\n"
       << response_body;
    
    std::string res = ss.str();
    write(fd, res.c_str(), res.length());
    close(fd);   // ONVIF 通常是短连接

    LOG_INFO("process http success, close socket.");
}

}
}