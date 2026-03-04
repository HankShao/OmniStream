#include "TcpServer.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include "Logger.h"

namespace OmniStream {
namespace Core {

TcpServer::TcpServer(EventLoop* main_loop, const std::string& ip, int port, int thread_num)
            :mMainLoop(main_loop), mThreadnum(thread_num)
{
    mListenfd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, IPPROTO_TCP);

    int opt = 1;
    setsockopt(mListenfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, ip.c_str(), &addr.sin_addr);

    bind(mListenfd, (struct sockaddr*)&addr, sizeof(addr));
    listen(mListenfd, SOMAXCONN);

    mAcceptChannel = std::unique_ptr<Channel>(new Channel(main_loop, mListenfd));
    mAcceptChannel->SetReadCallback([this] { HandleAccept(); });

    LOG_INFO("TcpServer" + ip + "create!");
}

void TcpServer::Start()
{
    // 1.初始化 Sub-Reactors
    mThreadPool = std::unique_ptr<ThreadPool>(new ThreadPool(mThreadnum));
    for (int i = 0; i < mThreadnum; i++){
        auto loop = std::unique_ptr<EventLoop>(new EventLoop());
        EventLoop* loop_ptr = loop.get();
        mSubLoops.push_back(std::move(loop));

        // 每个 Sub-Reactor 运行在独立线程
        mThreadPool->Enqueue([loop_ptr] { loop_ptr->Loop(); });
    }

    // 2. 主 Reactor 开始监听 Accept 事件
    mAcceptChannel->EnableReading();
}

void TcpServer::HandleAccept() {
    struct sockaddr_in addr;
    socklen_t len = sizeof(addr);

    // 使用 accept4 直接设置非阻塞
    int client_fd = accept4(mListenfd, (struct sockaddr*)&addr, &len, SOCK_NONBLOCK | SOCK_CLOEXEC);
    if (client_fd > 0) {
        // 轮训算法选择一个 Sub-Reactor
        EventLoop* target_loop = mSubLoops[mNextLoopIdx].get();
        mNextLoopIdx = (mNextLoopIdx + 1) % mThreadnum;

        if (mNewConnCb) {
            mNewConnCb(client_fd, target_loop);
        }
    }
}

TcpServer::~TcpServer()
{
    for(auto& loop : mSubLoops)
        loop->Quit();

    close(mListenfd);
    LOG_INFO("TcpServer exit!");
}



} // namespace Core
} // namespace OmniStream
