#pragma once
#include "OmniStream.h"            //继承公有接口
#include "../../core/TcpServer.h"  //引用核心层网络基座
#include "../../core/EventLoop.h"  //引用核心层事件循环
#include "./RtspSession.h"         //引用内部会话管理
#include <map>
#include <mutex>
#include <atomic>
#include <thread>
#include <condition_variable>

namespace OmniStream {
namespace Protocols {

class RtspServerImpl: public IOmniServer {
public:
    RtspServerImpl();
    ~RtspServerImpl();

    /**
     * @brief 初始化服务器配置
     * @param cfg 包含IP、端口、子线程数量等配置
     */
    bool Init(const ServerConfig& cfg) override;
 
    /**
     * @brief 启动服务器
     * 内部会启动线程池，并让主 EventLoop 进入监听状态
     */
    bool Start() override;

    /**
     * @brief 停止服务器并释放资源
     */
    void Stop() override;

    /**
     * @brief 发送媒体帧到所有已连接且处于 PLAYING 状态的客户端
     * @param frame 包含 NALU 数据和时间戳的媒体帧
     */
    void SendFrame(MediaFrame::Ptr frame) override;
 
    /**
     * @brief 返回当前服务器状态
     */
    bool IsRunning() override;

    /**
     * @brief 注册应用层回调接口
     * @param cb 应用层实现的回调类指针
     */
    void RegisterCallbacks(IServerCallbacks* cb) override;

private:
    /**
     * @brief 内部函数：处理新到来的 TCP 连接
     * @param fd 客户端套接字
     * @param su_loop 分配给该客户端的 子Reactor 循环
     */
    void OnNewConnection(int fd, Core::EventLoop* sub_loop);

private:
    // 配置信息
    ServerConfig mConfig;

    // 网络核心组件
    std::unique_ptr<Core::EventLoop> mMainloop;
    std::unique_ptr<Core::TcpServer> mTcpserver;

    //应用层回调指针
    std::mutex mUsermtx;
    IServerCallbacks* mUser_callbacks = nullptr;

    // 会话管理
    std::mutex mSessionmtx;
    // key fd, value:RtspSession
    std::map<int, std::shared_ptr<RtspSession>> mSessions;

    // 运行状态标识
    std::atomic<bool> mIsRunning;

private:
    // 定时器线程主函数
    void CleanupLoop();
    // 清理已断开的无效会话
    void CleanupSessions();

    std::thread mCleanupThread;
    std::condition_variable mCleanupCv;
};

} // namespace Protocols
} // namespace OmniStream