/*
 * JunoCash P2Pool - Logging
 */

#pragma once

#include "common.h"
#include <string>
#include <sstream>

namespace p2pool {

class Logger {
public:
    static Logger& instance();

    void set_level(LogLevel level);
    void log(LogLevel level, const std::string& message);

private:
    Logger() : level_(LogLevel::Info) {}
    LogLevel level_;
};

// Logging macros
#define LOG_DEBUG(msg) p2pool::Logger::instance().log(p2pool::LogLevel::Debug, msg)
#define LOG_INFO(msg) p2pool::Logger::instance().log(p2pool::LogLevel::Info, msg)
#define LOG_WARNING(msg) p2pool::Logger::instance().log(p2pool::LogLevel::Warning, msg)
#define LOG_ERROR(msg) p2pool::Logger::instance().log(p2pool::LogLevel::Error, msg)

} // namespace p2pool
