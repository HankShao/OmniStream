/**
 * 完善对 PushFrame 的分发以及对应用层回调的触发
 */
#include "./RtspServerImpl.h"
#include "../../common/Logger.h"

namespace OmniStream {
namespace Protocols {

RtspServerImpl::RtspServerImpl() : mUser_callbacks(nullptr), mIsRunning(false) {

}

RtspServerImpl::~RtspServerImpl() {
    Stop();
}

bool RtspServerImpl::Init(const ServerConfig& cfg)
{
    mConfig = cfg;
    
    try{
        // 1.创建主事件循环（Main Reactor）
        mMainloop = std::unique_ptr<Core::EventLoop>(new Core::EventLoop());

        // 2.创建 TCP 服务器并绑定到主循环 
        mTcpserver = std::unique_ptr<Core::TcpServer>(new Core::TcpServer(mMainloop.get(), cfg.ip, cfg.rtspPort, cfg.workThreads));

        //3. 核心解耦点：设置新连接到来时的处理逻辑
        mTcpserver->SetNewConnCallback(std::bind(&RtspServerImpl::OnNewConnection, this, std::placeholders::_1, std::placeholders::_2));

        LOG_INFO("RtspServer initialized on " + mConfig.ip + ":" + std::to_string(mConfig.rtspPort));
        return true;
    } catch(const std::exception& e) {
        LOG_ERROR("RtspServer  Init failed: " + std::string(e.what()));
        return false;
    }

    return true;
}

void RtspServerImpl::OnNewConnection(int fd, Core::EventLoop* sub_loop)
{
    // 1. 为新连接创建 RtspSession 实例
    // 该实例将被挂载到分配的 sub_loop 子线程上运行
    auto session = std::make_shared<RtspSession>(fd, sub_loop);

    // 2. 设置 Session 状态变化回调
    // 当客户端发送 PLAY 指令是，触发发送关键帧请求
    session->SetStateChangeCallback([this](const std::string& streamPath) {
        std::lock_guard<std::mutex> lock(mUsermtx);
        if (mUser_callbacks) {
            mUser_callbacks->OnRequestKeyFrame(streamPath);
        }
    });

    // 3. 将会话加入管理列表
    {
        std::lock_guard<std::mutex> lock(mSessionmtx);
        mSessions[fd] = session;
    }

    // 4. 启动会话解析（在子线程中启用 Epoll 监听）
    session->Start();

    LOG_INFO("New RTSP connection accepted, fd:" + std::to_string(fd));
}

bool RtspServerImpl::Start()
{
    if (mIsRunning)
        return false;
    mIsRunning = true;

    // 1. 启动子线程池（Sub Reactors）
    mTcpserver->Start();

    // 2. 启动会话清理定时器线程
    mCleanupThread = std::thread(&RtspServerImpl::CleanupLoop, this);

    // 3. 主线程进入阻塞监听状态（Main Reactor）
    LOG_INFO("RtspServer is running (Main-Sub Reactor  mode) with Cleanup Timer enabled 22.");
    mMainloop->Loop();

    return true;
}

void RtspServerImpl::Stop()
{
    if (!mIsRunning)
        return;
    
    mIsRunning = false;

    // 唤醒并停止清理线程
    mCleanupCv.notify_all();
    if (mCleanupThread.joinable()) {
        mCleanupThread.join();
    }

    // 停止主循环
    if (mMainloop) {
        mMainloop->Quit();
    }

    // 清理所有会话
    std::lock_guard<std::mutex> lock(mSessionmtx);
    mSessions.clear();

    LOG_INFO("RtspServer stopped.");
}

void RtspServerImpl::CleanupLoop()
{
    while (mIsRunning)
    {
        std::unique_lock<std::mutex> lock(mSessionmtx);
        // 每 10 秒执行一次清理检查
        mCleanupCv.wait_for(lock, std::chrono::seconds(10), [this]{ return !mIsRunning; });
        if (!mIsRunning)
            break;
        
        CleanupSessions();

    }
    
}

bool RtspServerImpl::IsRunning()
{
    return mIsRunning;
}

void RtspServerImpl::SendFrame(MediaFrame::Ptr frame)
{
    if (!mIsRunning || !frame)
        return;
    
    std::lock_guard<std::mutex> lock(mSessionmtx);

    // 广播帧数据给所有在线客户端
    // 注意：实际生产中，这里可以根据 frame->type (H264/H265) 分发给对应的Track
    auto it = mSessions.begin();
    while(it != mSessions.end()) {
        // 如果 Session 内部检测到连接断开，这里应当进行清理
        // 简化时间：假设 SendFrame 内部会处理无效链接
        if (it->second->IsAlive()) {
            it->second->SendFrame(frame);
        }
        
        it++;
    }
}

void RtspServerImpl::RegisterCallbacks(IServerCallbacks* cb)
{
    std::lock_guard<std::mutex> lock(mUsermtx);
    mUser_callbacks = cb;
}

void RtspServerImpl::CleanupSessions()
{
    // 注意：进入此函数前已持有 mSessionmtx
    int initcount = mSessions.size();

    for (auto it = mSessions.begin(); it != mSessions.end();){
        //判定条件：Session 内部标记已死 或 超过心跳时间
        if (!it->second->IsAlive()){
            LOG_WARN("Cleaning up dead session, fd: " + std::to_string(it->first));
            
            // 移除 Session
            // 此时 shared_ptr 计数减一，如果外部没有 PushFrame 在引用，Session 会析构
            it = mSessions.erase(it);
        }else{
            it++;
        }
    }

    int removed_count = initcount - mSessions.size();
    if (removed_count > 0) {
        LOG_INFO("Cleanup finished. Removed " + std::to_string(removed_count) + " dead sessions.");
    }
}


} // namespace Protocols
} // namespace OmniStream