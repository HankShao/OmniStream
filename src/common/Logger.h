#ifndef OMNISTREAM_COMMON_LOGGER_H
#define OMNISTREAM_COMMON_LOGGER_H

#include <iostream>
#include <string>
#include <mutex>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <cstring>
#include <cstdarg>
#include <cstdio>

namespace OmniStream
{
enum class LogLevel {
    DEBUG,
    INFO,
    WARN,
    ERROR
};
class Logger {
public:
    static Logger& Instance() {
        static Logger Instance;
        return Instance;
    }

    void Log(LogLevel level, const char* file, int line, const char* func, const std::string& msg) {
        std::lock_guard<std::mutex> lock(mMtx);
        
        // 1.获取当前时间（包含毫秒）
        auto now = std::chrono::system_clock::now();
        auto time_t_now = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;

        // 2.只提取文件名（去掉冗长的路径依赖）
        const char* filename = strrchr(file, '/');
        filename = (filename == nullptr)?file:filename+1;

        // 3.格式化输出
        std::cout << "[" << std::put_time(std::localtime(&time_t_now), "%Y-%m-%d %H:%M:%S")
                  << "." << std::setfill('0') << std::setw(3) << ms.count() << "]"
                  << "[" << LevelToString(level) << "]"
                  << "[" << filename << ":" << line << " " << func <<  "] "
                  << msg << std::endl;
    }

    void LogFormat(LogLevel level, const char* file, int line, const char* func, const char* format, ...) {
        char buf[1024];
        va_list args;
        va_start(args, format);
        vsnprintf(buf, sizeof(buf), format, args);
        va_end(args);
        Log(level, file, line, func, std::string(buf));
    }

private:
    Logger() = default;
    std::mutex mMtx;

    const char* LevelToString(LogLevel level) {
        switch(level) {
            case LogLevel::DEBUG: return "DEBUG";
            case LogLevel::WARN: return "WARN";
            case LogLevel::INFO: return "INFO";
            case LogLevel::ERROR: return "ERROR";
            default:return "UNKNOWN";
        }
    }
};

// --- 宏定义：这是实现“打印调用处信息”的关键 ---
#define LOG_DEBUG(msg)  OmniStream::Logger::Instance().Log(OmniStream::LogLevel::DEBUG, __FILE__, __LINE__, __FUNCTION__, msg)
#define LOG_INFO(msg)  OmniStream::Logger::Instance().Log(OmniStream::LogLevel::INFO, __FILE__, __LINE__, __FUNCTION__, msg)
#define LOG_WARN(msg)  OmniStream::Logger::Instance().Log(OmniStream::LogLevel::WARN, __FILE__, __LINE__, __FUNCTION__, msg)
#define LOG_ERROR(msg)  OmniStream::Logger::Instance().Log(OmniStream::LogLevel::ERROR, __FILE__, __LINE__, __FUNCTION__, msg)

#define LOG_DEBUGf(fmt, ...)  OmniStream::Logger::Instance().LogFormat(OmniStream::LogLevel::DEBUG, __FILE__, __LINE__, __FUNCTION__, fmt, ##__VA_ARGS__)
#define LOG_INFOf(fmt, ...)  OmniStream::Logger::Instance().LogFormat(OmniStream::LogLevel::INFO, __FILE__, __LINE__, __FUNCTION__, fmt, ##__VA_ARGS__)
#define LOG_WARNf(fmt, ...)  OmniStream::Logger::Instance().LogFormat(OmniStream::LogLevel::WARN, __FILE__, __LINE__, __FUNCTION__, fmt, ##__VA_ARGS__)
#define LOG_ERRORf(fmt, ...)  OmniStream::Logger::Instance().LogFormat(OmniStream::LogLevel::ERROR, __FILE__, __LINE__, __FUNCTION__, fmt, ##__VA_ARGS__)

} // namespace OmniStream


#endif
