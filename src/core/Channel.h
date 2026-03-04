/**
 * @brief 事件分发器，封装 FD 及其感兴趣的事件（EPOLLIN/EPOLLOUT）
 */
#ifndef OMNISTREAM_CORE_CHANNEL_H
#define OMNISTREAM_CORE_CHANNEL_H

#include <cstdint>
#include <functional>
#include <sys/epoll.h>

namespace OmniStream {
namespace Core {

class EventLoop;

class Channel {
public:
    using EventCallback = std::function<void()>;

    Channel(EventLoop* loop, int fd);
    ~Channel();

    void HandleEvent();

    void SetReadCallback(EventCallback cb) { mReadcb = std::move(cb); }
    void SetWriteCallback(EventCallback cb) { mWritecb = std::move(cb); }
    void SetCloseCallback(EventCallback cb) { mClosecb = std::move(cb); }

    int GetFd() const { return mFd; }
    uint32_t GetEvents() const { return mEvents; }

    void EnableReading();
    void DisableAll();
    void Remove();    

private:
    void Update();
    EventLoop* mLoop;
    int mFd;
    uint32_t mEvents;
    uint32_t mRevents; //实际发生事件

    EventCallback mReadcb;
    EventCallback mWritecb;
    EventCallback mClosecb;
};

} // namespace Core
} // namespace OmniStream

#endif
