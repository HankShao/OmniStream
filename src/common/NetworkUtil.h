#ifndef OMNISTREAM_COMMON_NETWORKUTIL_H
#define OMNISTREAM_COMMON_NETWORKUTIL_H

#include <string>
#include <ifaddrs.h>
#include <arpa/inet.h>
#include <netinet/in.h>

namespace OmniStream {
namespace Utils {

static std::string GetLocalIP() {
    struct ifaddrs *ifAddrStruct = nullptr;
    struct ifaddrs *ifa = nullptr;
    void *tmpAddrPtr = nullptr;
    std::string localIP = "127.0.0.1";

    getifaddrs(&ifAddrStruct);
    for (ifa = ifAddrStruct; ifa != nullptr; ifa = ifa->ifa_next) {
        if (!ifa->ifa_addr)
            continue;
        
        if (ifa->ifa_addr->sa_family == AF_INET) {
            tmpAddrPtr = &((struct sockaddr_in *)ifa->ifa_addr)->sin_addr;
            char addressBuffer[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, tmpAddrPtr, addressBuffer, INET_ADDRSTRLEN);

            std::string ifName = ifa->ifa_name;
            // 排除回环地址
            if(ifName.find("lo") == std::string::npos && std::string(addressBuffer) != "127.0.0.1") {
                localIP = addressBuffer;
                break;
            }
        }
    }

    if (ifAddrStruct != nullptr)
        freeifaddrs(ifAddrStruct);
    
    return localIP;
}


}
}




#endif
