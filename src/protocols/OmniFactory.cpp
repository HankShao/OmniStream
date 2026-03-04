#include "../../include/OmniStream.h"
#include "rtsp/RtspServerImpl.h" //引用内部私有实现
#include "onvif/OnvifServerImpl.h" //引用内部私有实现

namespace OmniStream{
    std::unique_ptr<IOmniServer> OmniFactory::CreateServer(const std::string& protocolType)
    {
        if (protocolType == "RTSP"){
            //返回内部实现的子类指针
            return std::unique_ptr<IOmniServer>(new Protocols::RtspServerImpl());
        }else if (protocolType == "ONVIF"){
            return std::unique_ptr<IOmniServer>(new Protocols::OnvifServerImpl());
        }

        return nullptr;
    }
} // namespace OmniStream