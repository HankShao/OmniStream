/**
 * @brief 网络基座，实现Main-Sub Reactor 逻辑
 */

#ifndef OMNISTREAM_CORE_TCPSERVER_H
#define OMNISTREAM_CORE_TCPSERVER_H

#include "EventLoop.h"
#include "Channel.h"
#include "ThreadPool.h"
#include <string>
#include <memory>
#include <functional>

namespace OmniStream {
namespace Core {

class TcpServer {
public:
    using NewConnCallback = std::function<void(int, EventLoop*)>;

    TcpServer(EventLoop* main_loop, const std::string& ip, int port, int thread_num);
    ~TcpServer();

    void Start();
    void SetNewConnCallback(NewConnCallback cb) { mNewConnCb = std::move(cb); }

private:
    void HandleAccept();

    EventLoop* mMainLoop;
    int mListenfd;
    std::unique_ptr<Channel> mAcceptChannel;

    int mThreadnum;
    std::unique_ptr<ThreadPool> mThreadPool;
    std::vector<std::unique_ptr<EventLoop>> mSubLoops;
    int mNextLoopIdx = 0;

    NewConnCallback mNewConnCb;
};




} // namespace Core 
} // namespace OmniStream 


#endif
