#ifndef OMNISTREAM_PROTOCOLS_RTSP_SESSION_H
#define OMNISTREAM_PROTOCOLS_RTSP_SESSION_H

#include "../../../include/OmniStream.h"
#include "../../core/Channel.h"
#include "../../core/EventLoop.h"
#include <string>
#include <vector>
#include <map>
#include <chrono>
#include <netinet/in.h>

namespace OmniStream {
namespace Protocols {

class RtspSession : public std::enable_shared_from_this<RtspSession> {
public:
    using StateCallback = std::function<void(const std::string&)>;

    RtspSession(int fd, Core::EventLoop* loop);
    ~RtspSession();

    void Start();
    void SetStateChangeCallback(StateCallback cb) { mfOn_State_Change = cb; }
    void SendFrame(MediaFrame::Ptr frame);

    // 检查会话是否存活
    bool IsAlive();

    // 更新活跃时间（在 HandleRead 中调用）
    void UpdateActivity() { mLastActiveTime = std::chrono::steady_clock::now();}

    // 标记为已死（在读取到 0 或者发生错误）
    void MarkAsDead();

private:
    void HandleRead();
    void ProcessRtspMessage(const std::string& msg);
    void HandleInterleavedData(const uint8_t*data, size_t len);

    // 信令处理器
    void OnOptions(const std::string& cseq);
    void OnDescribe(const std::string& cseq, const std::string& url);
    void OnSetup(const std::string& cseq, const std::string& transport, const std::string&  url);
    void OnPlay(const std::string& cseq);
    void OnTeardown(const std::string& cseq);
    void OnGetParameter(const std::string& cseq);

    // 辅助函数
    void SendRawResponse(const std::string& res);
    std::string GetHeader(const std::string& msg, const  std::string& key);
    void SendRtpOverTcp(int channel, const std::vector<uint8_t>& data);

private:
    int mFd;
    Core::EventLoop* mLoop;
    std::unique_ptr<Core::Channel> mChannel;
    StateCallback mfOn_State_Change;

    enum State {INIT, READY, PLAYING, STOP} mState;
    bool mIsOveTcp = false;
    uint8_t mRtpChannel = 0;

    // RTP状态
    int mRtpUdpfd = -1;
    struct sockaddr_in mClientRtpaddr;
    uint16_t mSeq = 0;
    uint32_t mSSRC = 0xDEADC0DE;
    uint32_t mLastts = 0;
    uint32_t mRtpServerPort = 8000;
    std::string mSession_id;
    std::string mRequest_buf; // 粘包处理

    std::atomic<bool> mIsDead{false};
    std::chrono::steady_clock::time_point mLastActiveTime = std::chrono::steady_clock::now();
};


} // namespace Protocols
} // namespace OmniStream
#endif
