/*
 * JunoCash P2Pool - Logging Implementation
 */

#include "log.h"
#include <iostream>
#include <chrono>
#include <iomanip>
#include <ctime>

namespace p2pool {

Logger& Logger::instance() {
    static Logger logger;
    return logger;
}

void Logger::set_level(LogLevel level) {
    level_ = level;
}

void Logger::log(LogLevel level, const std::string& message) {
    if (level < level_) {
        return;
    }

    // Get current time
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()
    ) % 1000;

    std::tm tm = *std::localtime(&time_t);

    // Format: YYYY-MM-DD HH:MM:SS.mmm [LEVEL] message
    std::cout << std::put_time(&tm, "%Y-%m-%d %H:%M:%S")
              << '.' << std::setfill('0') << std::setw(3) << ms.count()
              << " [";

    switch (level) {
        case LogLevel::Debug:   std::cout << "DEBUG"; break;
        case LogLevel::Info:    std::cout << "INFO "; break;
        case LogLevel::Warning: std::cout << "WARN "; break;
        case LogLevel::Error:   std::cout << "ERROR"; break;
    }

    std::cout << "] " << message << std::endl;
}

} // namespace p2pool
