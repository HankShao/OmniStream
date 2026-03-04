#include "OnvifServerImpl.h"
#include "../../core/HttpServer.h"
#include "../../common/Logger.h"
#include "../../common/NetworkUtil.h"

namespace OmniStream {
namespace Protocols {

bool OnvifServerImpl::Init(const ServerConfig& cfg) {
    mConfig = cfg;
    mMainLoop = std::unique_ptr<Core::EventLoop>(new Core::EventLoop());

    if (mConfig.ip.empty() || mConfig.ip == "0.0.0.0") {
        mDetectIP = Utils::GetLocalIP();
        LOG_INFO("Auto detected local IP:" + mDetectIP);
    }else{
        mDetectIP = mConfig.ip;
    }
    // 1. 初始化 HTTP 服务
    mHttpServer = std::unique_ptr<Core::HttpServer>(new Core::HttpServer(mMainLoop.get(), mConfig.ip, mConfig.OnvifPort, mConfig.workThreads)); //使用 0.0.0.0 监听所有的网卡
    mHttpServer->RegisterHandler("/onvif/device_service", [this](const std::string& path, const std::string& body) {
        if (body.find("GetCapabilities") != std::string::npos) {
            return std::string("<SOAP:Envelope>...<MediaXAddr>http://" + mDetectIP + ":" + std::to_string(mConfig.HttpPort) + "/onvif/media_service</MediaXAddr>...</SOAP:Envelope>");
        }
        return std::string("");
    });

    // 2. 注册 ONVIF 核心路径处理器
    mHttpServer->RegisterHandler("/onvif/media_service", [this](const std::string& path, const std::string& body) {
        if (body.find("GetStreamUri") != std::string::npos) {
            // 返回我们在 RTSP 模块中实现的地址
            return std::string("<SOAP:Envelope>...<Uri>http://" + mDetectIP + ":" + std::to_string(mConfig.rtspPort) + "/live</Uri>...</SOAP:Envelope>");
        }
        return std::string("");
    });

    // 3. 初始化发现服务
    mDiscovery = std::unique_ptr<WsDiscovery>(new WsDiscovery(mMainLoop.get(), mConfig.OnvifPort, mDetectIP));

    return true;
}

bool OnvifServerImpl::Start() {
    LOG_INFO("ONVIF Server starting...");
    mHttpServer->Start();
    mDiscovery->Start();
    mMainLoop->Loop();
    return true;
}

void OnvifServerImpl::Stop(){
    
}

bool OnvifServerImpl::IsRunning() {
    return true;
}

void OnvifServerImpl::RegisterCallbacks(IServerCallbacks* cb)
{

}


}
}