#include "akira/core/Log.hpp"
#include <chrono>
#include <iostream>

namespace akira::core {

void Logger::Log(LogLevel level, std::string_view message) {
    const char* tag = "INFO";
    switch (level) {
        case LogLevel::Debug: tag = "DEBUG"; break;
        case LogLevel::Info:  tag = "INFO";  break;
        case LogLevel::Warn:  tag = "WARN";  break;
        case LogLevel::Error: tag = "ERROR"; break;
    }

    auto now = std::chrono::system_clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;
    auto timer = std::chrono::system_clock::to_time_t(now);
    std::tm bt{};
#if defined(_WIN32)
    localtime_s(&bt, &timer);
#else
    localtime_r(&timer, &bt);
#endif

    std::cout << std::format("[{:02d}:{:02d}:{:02d}.{:03d}] [AKIRA] [{}] {}\n",
                             bt.tm_hour, bt.tm_min, bt.tm_sec, static_cast<int>(ms.count()),
                             tag, message);
}

} // namespace akira::core

