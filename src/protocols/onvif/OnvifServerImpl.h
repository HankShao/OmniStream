#ifndef OMNISTREAM_PROTOCOLS_ONVIF_SERVER_IMPL_H
#define OMNISTREAM_PROTOCOLS_ONVIF_SERVER_IMPL_H

#include "../../../include/OmniStream.h"
#include "../../core/TcpServer.h"
#include "../../core/HttpServer.h"
#include "WsDiscovery.h"

namespace OmniStream {
namespace Protocols {

class OnvifServerImpl : public IOmniServer {
public:
    OnvifServerImpl() = default;
    bool Init(const ServerConfig& cfg) override;
    void RegisterCallbacks(IServerCallbacks* cb) override;
    bool Start() override;
    void Stop() override;
    bool IsRunning() override;
    void SendFrame(MediaFrame::Ptr frame) override { /* ONVIF不直接发流 */ }

private:
    void OnNewHttpConnection(int fd, Core::EventLoop* loop);
    ServerConfig mConfig;
    std::unique_ptr<Core::EventLoop> mMainLoop;
    std::unique_ptr<Core::HttpServer> mHttpServer;   // 承载SOAP的HTTP服务器
    std::unique_ptr<WsDiscovery> mDiscovery;        // 发现服务
    std::string mDetectIP;
};


}
}


#endif
