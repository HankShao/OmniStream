#include "WsDiscovery.h"
#include "../../common/Logger.h"
#include <sys/socket.h>
#include <arpa/inet.h>

// ONVIF 的第一步：响应组播 Probe
namespace OmniStream {
namespace Protocols {

WsDiscovery::WsDiscovery(Core::EventLoop* loop, int onvifPort, const std::string& onvifIP) : mOnvifPort(onvifPort), mOnvifIP(onvifIP), mLoop(loop) {
    mFd = socket(AF_INET, SOCK_DGRAM, 0);
    int opt = 1;
    setsockopt(mFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    if (mOnvifPort != 3702)
        LOG_WARNf("ONVIF port:%d maybe errror.", mOnvifPort);
    addr.sin_port = htons(mOnvifPort);  //搜索阶段固定 UDP 3702端口
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    bind(mFd, (struct sockaddr*)&addr, sizeof(addr));

    // 加入组播组 239.255.255.250
    struct ip_mreq mreq;
    mreq.imr_multiaddr.s_addr = inet_addr("239.255.255.250");
    mreq.imr_interface.s_addr = htonl(INADDR_ANY);
    setsockopt(mFd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq));

    mChannel = std::unique_ptr<Core::Channel>(new Core::Channel(mLoop, mFd));

}

void WsDiscovery::Start() {
    mChannel->SetReadCallback([this](){
        char buf[4096];
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
        int n = recvfrom(mFd, buf, sizeof(buf), 0, (struct sockaddr*)&client_addr, &addr_len);
        if (n > 0) {
            LOG_INFO("ONVIF Discovery Probe received.");
            SendProbeMatch(client_addr);
        }
    });

    mChannel->EnableReading();
}

void WsDiscovery::SendProbeMatch(struct sockaddr_in& clientAddr) {
    // 返回包含 Device Service 地址的 XML
    std::string xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
                      "<SOAP-ENV:Envelope ...><d:XAddrs>http://" + mOnvifIP + ":" + std::to_string(mOnvifPort) + "/onvif/device_service</d:XAddrs> ... </SOAP-ENV:Envelope>";
    sendto(mFd, xml.c_str(), xml.length(), 0, (struct sockaddr*)&clientAddr, sizeof(clientAddr));
}

}
}