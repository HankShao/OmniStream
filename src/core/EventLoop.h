/**
 * @brief Reactor 核心，负责Epoll轮训
 */

 #ifndef OMNISTREAM_CORE_EVENTLOOP_H
 #define OMNISTREAM_CORE_EVENTLOOP_H

#include <vector>
#include <atomic>
#include <mutex>
#include <sys/epoll.h>
#include <memory>

namespace OmniStream {
namespace Core {

class Channel;

class EventLoop
{
public:
    EventLoop();
    ~EventLoop();

    void Loop();
    void Quit();

    void UpdateChannel(Channel* channel);
    void RemoveChannel(Channel* channel);

private:
    // 内部唤醒逻辑
    void Wakeup();
    // 处理唤醒事件
    int  mWakeupfd;  // 用于唤醒的 eventfd
    std::unique_ptr<Channel> mWakeupChn;  //包装 mWakeupfd 的 Channel
    void HandleWakeup();

private:
    int mEpollfd;
    std::atomic<bool> mQuit;
    std::vector<struct epoll_event> mEpollEvents;
    static const int kMaxEvents = 1024; 

};

} // namespace Core
} // namespace OmniStream


 #endif
