#include "Channel.h"
#include "EventLoop.h"
#include <unistd.h>

namespace OmniStream {
namespace Core {

Channel::Channel(EventLoop *loop, int fd) : mLoop(loop), mFd(fd), mEvents(0), mRevents(0) {}

Channel::~Channel(){
    //不在此处关闭fd，由 Session 或者 Server 管理
}

void Channel::Update() {
    mLoop->UpdateChannel(this);
}

void Channel::EnableReading() {
    mEvents |= (EPOLLIN | EPOLLET); //使用边缘触发
    Update();
}

void Channel::DisableAll() {
    mEvents = 0;
    Update();
}

void Channel::Remove() {
    mLoop->RemoveChannel(this);
}

void Channel::HandleEvent() {
    // 实际发生的事件保存在 mEvents 中，由 EventLoop 在 Loop 时通过某种方式传递 （此处简化处理）
    // 在本 Reactor 实现中，EventLoop 直接在检测到时间后调用 HandleEvent
    if (mReadcb)
        mReadcb();
}

}   // Core
}   // namespace OmniStream