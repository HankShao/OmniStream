

#include "EventLoop.h"
#include "Channel.h"
#include <unistd.h>
#include <sys/eventfd.h>
#include <algorithm>

namespace OmniStream  {
namespace Core {

EventLoop::EventLoop() : mEpollfd(epoll_create1(EPOLL_CLOEXEC)),
                         mQuit(false),
                         mEpollEvents(kMaxEvents)
{
    // 1. 创建 eventfd，用于跨线程唤醒
    mWakeupfd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);

    // 2. 将 mWakeupfd 封装成 Channel 并注册到本 Loop 中
    mWakeupChn = std::unique_ptr<Channel>(new Channel(this, mWakeupfd));
    mWakeupChn->SetReadCallback([this] { HandleWakeup(); });
    mWakeupChn->EnableReading();
}

EventLoop::~EventLoop()
{
    close(mWakeupfd);
    close(mEpollfd);
}

void EventLoop::Loop() 
{
    while (!mQuit) {
        // 阻塞等待，退出时 Wakeup() 唤醒
        int numEvent = epoll_wait(mEpollfd, mEpollEvents.data(), kMaxEvents, -1);
        if (numEvent < 0){
            if (errno == EINTR)
                continue;  //排除信号中断
            break;
        }

        for (int i = 0; i < numEvent; ++i){
            Channel* ch = static_cast<Channel *>(mEpollEvents[i].data.ptr);
            ch->HandleEvent();
        }
    }
}
 
void EventLoop::UpdateChannel(Channel* ch) {
    struct epoll_event ev;
    ev.events = ch->GetEvents();
    ev.data.ptr = ch;

    // 尝试 ADD，如果已存在则 MOD
    if (epoll_ctl(mEpollfd, EPOLL_CTL_ADD, ch->GetFd(), &ev) == -1){
        epoll_ctl(mEpollfd, EPOLL_CTL_MOD, ch->GetFd(), &ev);
    }
}

void EventLoop::RemoveChannel(Channel* ch) {
    epoll_ctl(mEpollfd, EPOLL_CTL_DEL, ch->GetFd(), nullptr);
}

void EventLoop::Wakeup() {
    uint64_t one = 1;
    // 向 eventfd 写入数据，触发 epoll_wait 返回
    (void)write(mWakeupfd, &one, sizeof(one));
}

void EventLoop::HandleWakeup() {
    uint64_t one;
    // 读出数据，清空计数器，防止电平触发不断触发
    (void)read(mWakeupfd, &one, sizeof(one));
}

void EventLoop::Quit() {
    mQuit = true;
    //设置标志位后，立即唤醒阻塞中的 epoll_wait()
    Wakeup();
}



} // namespace Core
} // namespace OmniStream


