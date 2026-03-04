/**
 * @brief 信令交互逻辑与 TCP/UDP 双模发送逻辑
 */
#include "RtspSession.h"
#include "RtpPacketizer.h"
#include "../../common/Logger.h"
#include <sstream>
#include <unistd.h>
#include <arpa/inet.h>



namespace OmniStream {
namespace Protocols {

RtspSession::RtspSession(int fd, Core::EventLoop* loop)
        : mFd(fd), mLoop(loop), mState(INIT){
    mChannel = std::unique_ptr<Core::Channel>(new Core::Channel(loop, fd));
    mSession_id = "OS_" + std::to_string(rand() % 1000000);
}

RtspSession::~RtspSession() {
    if (mRtpUdpfd > 0) {
        close(mRtpUdpfd);
        mRtpUdpfd = -1;
    }
        
    if (mFd > 0) {
        close(mFd);
        mFd = -1;
    }
       
}

void RtspSession::Start() {
    mChannel->SetReadCallback([this] { HandleRead(); });
    mChannel->EnableReading();
}

void RtspSession::HandleRead() {
    uint8_t buf[4096];
    // 1. 尝试从套接字读取数据
    int n = read(mFd, buf, sizeof(buf));
    if (n == 0) {
        // 客户端主动关闭了连接（FIN）
        LOG_INFO("Client closed connection (EOF), fd: " + std::to_string(mFd));
        MarkAsDead();  // 必须立即处理，否则 epoll_wait 会疯转
        return;
    }else if (n < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK)
            return;
        LOG_ERROR("Read error,fd: " + std::to_string(mFd));
        MarkAsDead(); // 读对端出错立即处理
        return;
    }

    // 读到客户端数据说明链路是通的，刷新活跃时间
    UpdateActivity();

    // 工业标准：判断是否为 TCP 交织数据（以 '$' 0x24 开头）
    if (buf[0] == 0x24){
        HandleInterleavedData(buf, n);
    } else {
        mRequest_buf.append((char *)buf, n);
        if (mRequest_buf.find("\r\n\r\n") != std::string::npos) {
            ProcessRtspMessage(mRequest_buf);
            mRequest_buf.clear();
        }
    }
}
void RtspSession::HandleInterleavedData(const uint8_t*data, size_t len)
{

}

void RtspSession::ProcessRtspMessage(const std::string& msg) {
    std::istringstream iss(msg);
    std::string method, url, version;
    iss >> method >> url >> version;
    
    std::string cseq = GetHeader(msg, "CSeq");
    if (cseq.empty())
        cseq = "0";

    if (method == "OPTIONS")
        OnOptions(cseq);
    else if (method == "DESCRIBE")
        OnDescribe(cseq, url);
    else if (method == "SETUP")
        OnSetup(cseq, GetHeader(msg, "Transport"), url);
    else if (method == "PLAY")
        OnPlay(cseq);
    else if (method == "TEARDOWN")
        OnTeardown(cseq);
    else if (method == "GET_PARAMETER" || method == "SET_PARAMETER")
        OnGetParameter(cseq);
    else {
        LOG_WARN("[RTSP] method: " + method + " is unsupport!");
        SendRawResponse("RTSP/1.0 501 Not Implemented\r\nCSeq: " + cseq + "\r\n"); //不支持方法返回 501
    }
       
}

/**
 * OPTIONS：返回服务器支持的方法
 */
void RtspSession::OnOptions(const std::string& cseq) {
    std::string res = "RTSP/1.0 200 OK\r\n"
                      "CSeq: " + cseq + "\r\n"
                      "Public: OPTIONS, DESCRIBE, SETUP, PLAY, TEARDOWN, Get_PARAMETER\r\n"
                      "\r\n";
    SendRawResponse(res);
    //此时 HandleRead 中已经调用了 UpdateActivity()，所以无需额外操作
}

/**
 * DESCRIBE：返回媒体描述信息（SDP）
 */
void RtspSession::OnDescribe(const std::string& cseq, const std::string& url) {
    // 工业标准：SDP 描述了媒体编码、采样率和控制路径
    std::stringstream sdp;
    sdp << "v=0\r\n"
        << "o=- 0 0 IN IP4 0.0.0.0\r\n"
        << "s=OmniStream Live Session\r\n"
        << "c=IN IP4 0.0.0.0\r\n"
        << "t=0 0\r\n"
        << "m=video 0 RTP/AVP 96\r\n"  //96 是 H264 的常用 Payload Type
        << "a=rtpmap:96 H264/90000\r\n"
        << "a=fmtp:96 packetization-mode=1;profile-level-id=640029\r\n"  //High profile + Profile IOP + Level 4.1
        << "a=control:track0\r\n";    //这里的 track0 与 SETUP 中的 URL对应
    
    std::string sdp_content = sdp.str();
    std::stringstream res;
    res << "RTSP/1.0 200 OK\r\n"
        << "CSeq: " << cseq << "\r\n"
        << "Content-Type: application/sdp\r\n"
        << "Content-Length: " << sdp_content.length() << "\r\n"
        << "\r\n"
        << sdp_content;
    
    SendRawResponse(res.str());
}

/**
 * 建立和初始化客户端与服务器之间的媒体流传输会话
 */
void RtspSession::OnSetup(const std::string& cseq, const std::string& transport, const std::string&  url) {
    std::string transport_res;

    if (transport.find("TCP") != std::string::npos || transport.find("interleaved") != std::string::npos) {
        // RTP Over TCP 模式
        mIsOveTcp = true;

        // 简单提取 interleaved = 0-1中的0
        size_t pos = transport.find("interleaved=");
        if (pos != std::string::npos) {
            mRtpChannel = std::stoi(transport.substr(pos+12, 1));
        }

        transport_res = "RTP/AVP/TCP;unicast;interleaved=" + std::to_string(mRtpChannel) + "-" + std::to_string(mRtpChannel+1);
    } else {
        // RTP Over UDP模式
        mIsOveTcp = false;
        // 1. 创建RTP UDP 套接字
        mRtpUdpfd = socket(AF_INET, SOCK_DGRAM, 0);

        // 2. 寻找并绑定本地偶数端口
        struct sockaddr_in local_addr;
        memset(&local_addr, 0, sizeof(local_addr));
        local_addr.sin_family = AF_INET;
        local_addr.sin_addr.s_addr = htonl(INADDR_ANY);
        local_addr.sin_port = htons(mRtpServerPort);
        bind(mRtpUdpfd, (struct sockaddr*)&local_addr, sizeof(local_addr));

        uint16_t client_port = 0;
        size_t pos = transport.find("client_port=");
        if (pos != std::string::npos) {
            client_port = std::stoi(transport.substr(pos+12, 5));
        }

        socklen_t addr_len = sizeof(mClientRtpaddr);
        getpeername(mFd, (struct sockaddr*)&mClientRtpaddr, &addr_len);
        mClientRtpaddr.sin_port = htons(client_port);
        transport_res = "RTP/AVP;unicast;client_port=" + std::to_string(client_port) + "-" + std::to_string(client_port+1)
                        + ";server_port=" + std::to_string(mRtpServerPort) + "-" + std::to_string(mRtpServerPort+1) + "\r\n";
        
    }

    mState = READY;
    std::string res = "RTSP/1.0 200 OK\r\nCSeq: " + cseq + "\r\n" +
                      "Transport: " + transport_res + ";ssrc=" + std::to_string(mSSRC) + "\r\n" + 
                      "Session: " + mSession_id + "\r\n\r\n";
    SendRawResponse(res);
}

/**
 * PLAY：开始发送码流
 */
void RtspSession::OnPlay(const std::string& cseq) {
    if (mState != READY && mState != PLAYING) {
        SendRawResponse("RTSP/1.0 455 Method Not Valid In This State \r\nCSeq: " + cseq + "\r\n\r\n");
        return;
    }

    std::stringstream res;
    res << "RTSP/1.0 200 OK\r\n"
        << "CSeq: " << cseq << "\r\n"
        << "Session: " << mSession_id << "\r\n"
        << "Range: npt=now-\r\n"   //表示直播流从当前点开始
        << "RTP-Info: url=track0;seq=" << mSeq << ";rtptime=" << mLastts << "\r\n"
        << "\r\n";
    
    mState = PLAYING;

    SendRawResponse(res.str());

    // 核心逻辑：触发应用层回调请求 I 帧，确保客户端能立即解码
    if (mfOn_State_Change){
        mfOn_State_Change("live/stream");   //这里的路径可以根据逻辑动态解析
    }
    
}

void RtspSession::OnTeardown(const std::string& cseq) {
    std::stringstream res;
    res << "RTSP/1.0 200 OK\r\n"
       << "CSeq: " << cseq << "\r\n"
       << "Session: " << mSession_id << "\r\n"
       << "\r\n";
    SendRawResponse(res.str());

    // 标记为已死，等待 Cleanup 线程回收
    MarkAsDead();
}

void RtspSession::SendFrame(MediaFrame::Ptr frame) {
    if (mState != PLAYING)
        return;
    if (mFd < 0)
        return;

    auto rtp_packets = RtpPacketizer::PackH264(frame, mSeq, mSSRC);
    for (auto& pkt : rtp_packets) {
        if (mIsOveTcp) {
            //LOG_INFO("TCP data:" + std::to_string(reinterpret_cast<uintptr_t>(pkt.data())) + " len:" + std::to_string(pkt.size()));
            SendRtpOverTcp(mRtpChannel, pkt);
        } else {
            //LOG_INFO("UDP data:" + std::to_string(reinterpret_cast<uintptr_t>(pkt.data())) + " len:" + std::to_string(pkt.size()));
            sendto(mRtpUdpfd, pkt.data(), pkt.size(), 0, (struct sockaddr*)&mClientRtpaddr, sizeof(mClientRtpaddr));
        }
    }
}
void RtspSession::OnGetParameter(const std::string& cseq) {
    std::stringstream res;
    res << "RTSP/1.0 200 OK\r\n"
       << "CSeq: " << cseq << "\r\n"
       << "Session: " << mSession_id << "\r\n"
       << "\r\n";
    SendRawResponse(res.str());
    // 测试
}

void RtspSession::SendRtpOverTcp(int channel, const std::vector<uint8_t>& data) {
    uint8_t head[4];
    head[0] = 0x24;
    head[1] = static_cast<uint8_t>(channel);
    head[2] = (data.size() >> 8) & 0xFF;
    head[3] = data.size() & 0xFF;

    ssize_t ret = write(mFd, head, 4);
    if (ret < 0) {
        LOG_ERROR("write failed!");
    }
    ret = write(mFd, data.data(), data.size());
    if (ret < 0) {
        LOG_ERROR("write failed!");
    }
}

// 其余信令处理逻辑省略
// 包含OnOptions, OnDescribe(生产SDP)，OnPlay(回调请求I帧)，OnTeardown

std::string RtspSession::GetHeader(const std::string& msg, const std::string& key) {
    size_t pos = msg.find(key + ": ");
    if (pos == std::string::npos)
        return "";
    size_t start = pos + key.length() + 2;
    size_t end = msg.find("\r\n", start);
    return msg.substr(start, end - start);
}

void RtspSession::SendRawResponse(const std::string& res) {
    ssize_t ret = write(mFd, res.c_str(), res.length());
    if (ret < 0) {
        LOG_ERROR("write failed!");
    }
}

bool RtspSession::IsAlive() {
    if (mIsDead)
        return false;
    auto now = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::seconds>(now - mLastActiveTime);
    // 如果超过 60 秒没有任何信令请求，判定未超时（心跳）
    if (duration.count() > 60) {
        return false;
    }

    return true;
}

void RtspSession::MarkAsDead() {
    if (mIsDead)
        return;  //防止重复进入
    mIsDead = true;
    
    LOG_INFO("Closing session and removing from Epoll, fd: " + std::to_string(mFd));

    // 1. 立即停止 Epoll 监听
    if (mChannel) {
        mChannel->DisableAll();   // 内部调用 epoll_ctl(MOD, events=0)
        mChannel->Remove();       // 内部调用 epoll_ctl(DEL)
    }

    // 2. 立即关闭套接字（非常重要！）
    // 关闭 fd 后，内核会自动将其从所有的 epoll 实例中移除
    if (mFd >= 0) {
        close(mFd);
        mFd = -1;
        // 注意：将 fd 置为 -1，防止析构函数二次关闭报错
        // 但要注意如果有其他地方引用此 fd，需要同步处理
    }
   
    if (mRtpUdpfd >= 0) {
        close(mRtpUdpfd);
        mRtpUdpfd = -1;
    }
}

} // namespace Protocols
} // namespace OmniStream