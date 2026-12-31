#include "Logger.h"

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iostream>
#include <mutex>

namespace signcast {
namespace logger {
namespace util {

/*
 * @brief: 把等级变成固定的英文单词，写进日志行。
 * @param: level 这一条日志的等级，来自 log 的参数
 * @retval: DEBUG、INFO、WARN、ERROR 之一。不认识的值返回 UNKNOWN
 */
const char* levelName(LogLevel level) {
    switch (level) {
    case DEBUG:
        return "DEBUG";
    case INFO:
        return "INFO";
    case WARN:
        return "WARN";
    case ERROR:
        return "ERROR";
    }
    return "UNKNOWN";
}

LogLevel nameToLevel(const std::string& name) {
    if (name == "DEBUG") {
        return LogLevel::DEBUG;
    } else if (name == "INFO") {
        return LogLevel::INFO;
    } else if (name == "WARN") {
        return LogLevel::WARN;
    } else if (name == "ERROR") {
        return LogLevel::ERROR;
    }
    return LogLevel::DEBUG;
}

/*
 * @brief: 取当前本地时间，精确到毫秒。
 * @retval: 形如 2026-12-09 21:00:01.123。取时间失败时返回空字符串
 */
std::string localTimeText() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t seconds = std::chrono::system_clock::to_time_t(now);
    const int millis = static_cast<int>(
        std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000);
    std::tm localTime {};
    if (localtime_r(&seconds, &localTime) == nullptr) {
        return "";
    }
    char timeText[32];
    if (std::strftime(timeText, sizeof timeText, "%Y-%m-%d %H:%M:%S", &localTime) == 0) {
        return "";
    }
    char withMillis[40];
    std::snprintf(withMillis, sizeof withMillis, "%s.%03d", timeText, millis);
    return withMillis;
}

}  // namespace util

/*
 * @brief: 记下这次进程要使用的级别、日志文件和控制台开关。
 * @param: level 最低要保留的级别，来自 getInstance 的参数
 * @param: path 日志文件路径，来自 getInstance。空字符串表示不写文件
 * @param: console 是否同时打到终端，来自 getInstance
 */
Logger::Logger(const LogLevel& level, const std::string& path, const bool& console)
    : m_level(level), m_logFile(path), m_console(console) {}


Logger &Logger::getInstance() {
    static Logger instance;
    return instance;
}

void Logger::init(LogLevel level, const std::string &logFile, bool useConsole) {
    std::lock_guard<std::mutex> lock(m_writeMtx);
    if (m_initialized) {
        return ;
    }
    m_level = level;
    m_logFile = logFile;
    m_console = useConsole;
    m_initialized = true;
}

void Logger::log(LogLevel level, const char *fmt, ...) {
    /* 没格式串，或者这条比设置的级别更轻，就不写。 */
    if (fmt == nullptr || level < m_level || m_initialized == false) {
        return;
    }

    va_list args;
    va_start(args, fmt);
    va_list argsCopy;
    va_copy(argsCopy, args);
    const int length = std::vsnprintf(nullptr, 0, fmt, args);
    va_end(args);
    if (length < 0) {
        va_end(argsCopy);
        return;
    }

    std::string text(static_cast<std::size_t>(length), '\0');
    if (length > 0) {
        std::vsnprintf(text.data(), static_cast<std::size_t>(length) + 1, fmt,
                    argsCopy);
    }
    va_end(argsCopy);

    /* 固定成 [本地时间][等级]: 再跟一个制表符和调用方拼好的内容，等级和正文分开。
    */
    const std::string line =
        "[ " + util::localTimeText() + " ][" + util::levelName(level) + "]:\t" + text;
    std::lock_guard<std::mutex> lock(m_writeMtx);
    if (m_console) {
        std::cerr << line << '\n';
    }
    if (m_logFile.empty()) {
        return;
    }
    std::ofstream file(m_logFile, std::ios::app);
    if (file) {
        file << line << '\n';
    }
}

}  // namespace logger
}  // namespace signcast
