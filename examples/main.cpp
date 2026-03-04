#include <iostream>
#include <thread>
#include <OmniStream.h>

// 1.应用层实现回调接口
class MyAppHandler:public OmniStream::IServerCallbacks {
public:
    void OnRequestKeyFrame(const std::string& streamPath) override {
        std::cout << "[App] Rec OmniStream req Path: " << streamPath << " Need keyFrmame!" << std::endl;
        
        // Encoder.ForceIDR()
        return;
    }

    void OnClientEvent(const std::string& clientIp, bool connected) override {
        std::cout << "[App] Client " << clientIp << (connected?" connected":" disconnected") << std::endl;

        return;
    }
};

int main(void)
{
    // 2.创建服务器
    auto server = OmniStream::OmniFactory::CreateServer("RTSP");

    // 3.实例化回调处理对象
    MyAppHandler MyAppHandler;
    server->RegisterCallbacks(&MyAppHandler);

    // 4.配置并启动
    OmniStream::ServerConfig cfg;
    cfg.rtspPort = 8554;
    server->Init(cfg);

    std::thread srv_thread([&]() { server->Start();});

    // 5.模拟数据产生
    while (true) {
        auto frame = std::make_shared<OmniStream::MediaFrame>();

        //填充数据
        server->SendFrame(frame);
        
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
    }

    srv_thread.join();

    return 0;
}
