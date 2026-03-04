#ifndef OMNISTREAM_PROTOCOLS_ONVIF_WSDISCOVERY_H
#define OMNISTREAM_PROTOCOLS_ONVIF_WSDISCOVERY_H
#include "../../core/EventLoop.h"
#include "../../core/Channel.h"
#include <netinet/in.h>

namespace OmniStream {
namespace Protocols {

class WsDiscovery {
public:
    WsDiscovery(Core::EventLoop* loop, int onvifPort, const std::string& onvifIP);
    void Start();

private:
    void HandleProbe();  // 处理搜索请求
    void SendProbeMatch(struct sockaddr_in& clientAddr);

    int mFd;
    int mOnvifPort;
    std::string mOnvifIP;
    Core::EventLoop* mLoop;
    std::unique_ptr<Core::Channel>  mChannel;
};


} // namespace Protocols
}

#endif
