这是一个为您设计的 **OmniStream** 项目 `README.md`。它涵盖了项目简介、架构说明、编译指南以及快速上手示例。

---

# OmniStream

**OmniStream** 是一个基于 C++11 开发的高性能多协议流媒体服务端功能库。它采用 **Main-Sub Reactor** 多线程模型，旨在提供低延迟、高并发的流媒体协议转换与分发能力。

## 🚀 特性

*   **高性能架构**：基于 Linux Epoll 的边缘触发（ET）模式，采用主从 Reactor 模型，轻松支撑高并发连接。
*   **多协议支持**：目前已实现完整的 **RTSP** 服务端（支持 H.264），并预留了 **GB28181** 和 **ONVIF** 的解耦接口。
*   **统一接口**：对外暴露精简的 C++ API，屏蔽复杂的信令交互与 RTP 封包细节。
*   **模块化设计**：核心引擎（Core）、协议逻辑（Protocols）与通用组件（Common）完全解耦，易于扩展新协议。

## 📂 目录结构

```text
OmniStream/
├── api/              # 对外统一接口 (C/C++ API)
├── common/           # 通用工具类 (日志、媒体帧 MediaFrame 定义)
├── core/             # 底层核心引擎 (Epoll, Reactor模型, TcpServer, 线程池)
├── protocols/        # 协议插件层
│   └── rtsp/         # RTSP 状态机、RTP 封包实现
├── examples/         # 示例程序 (Demo)
├── obj/              # 编译中间件 (自动生成)
├── Makefile          # 自动化编译脚本
└── libOmniStream.so  # 生成的动态链接库
```

## 🛠️ 环境要求

*   **操作系统**：Linux (Ubuntu 18.04+ / CentOS 7+ 等)
*   **编译器**：G++ 4.8.5 或更高版本 (支持 C++11)
*   **工具**：Make

## 📦 编译安装

在项目根目录下执行以下命令：

```bash
# 编译生成动态库 libOmniStream.so 和演示程序 omni_demo
make

# 如果需要清理编译产物
make clean
```

## 💡 快速上手

### 1. 启动 RTSP 服务端并推流
通过 `OmniFactory` 创建实例，并调用 `PushFrame` 接口注入 H.264 视频帧。

```cpp
#include "api/OmniStream.h"
#include <thread>

int main() {
    // 创建 RTSP 服务实例
    auto server = OmniStream::OmniFactory::CreateServer("RTSP");

    // 配置参数
    OmniStream::ServerConfig cfg;
    cfg.port = 8554;
    cfg.threads = 4; // 开启 4 个 IO 处理线程

    if (server->Init(cfg)) {
        // 在后台启动服务器循环
        std::thread([&]() { server->Start(); }).detach();

        // 模拟外部推流逻辑
        while (true) {
            auto frame = std::make_shared<OmniStream::MediaFrame>();
            frame->type = OmniStream::FrameType::VIDEO_H264;
            // 填充 frame->data (NALU 数据) 和 frame->timestamp
            server->PushFrame(frame);
            
            std::this_thread::sleep_for(std::chrono::milliseconds(40));
        }
    }
    return 0;
}
```

### 2. 播放测试
服务端运行后，可以使用 VLC 或 ffplay 进行拉流测试：

```bash
ffplay rtsp://127.0.0.1:8554/live
```

## 核心设计说明

*   **Core (Epoll 引擎)**：`MainLoop` 线程负责监听 `accept`，并将新客户端通过轮询算法分配给 `SubLoop` 线程池。
*   **Protocols (RTSP)**：实现了完整的信令状态机（OPTIONS, DESCRIBE, SETUP, PLAY），支持 H.264 NALU 自动进行 RTP FU-A 分片。
*   **Memory Management**：媒体帧采用 `std::shared_ptr` 进行引用计数管理，确保在多线程分发过程中的内存安全与零拷贝。

## 🗺️ 路线图 (Roadmap)

- [x] 高性能 Main-Sub Reactor 引擎
- [x] RTSP 服务端基础功能 (RTP Over UDP)
- [ ] RTSP TCP Interleaved 模式支持
- [ ] GB28181 国标服务端协议接入
- [ ] ONVIF 设备发现与媒体服务模拟
- [ ] 动态内存池优化

---
**OmniStream** - 让流媒体服务端开发更简单。


