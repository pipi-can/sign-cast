#ifndef __LOGGER_H__
#define __LOGGER_H__

#include <string> 
#include <mutex>

namespace signcast {
namespace logger {

enum LogLevel {
    DEBUG   = 0, 
    INFO, 
    WARN, 
    ERROR
};

namespace util {

/*
 * @brief: 把配置里的等级名字转成枚举值。
 * @param: name 来自配置的等级字符串
 * @retval: DEBUG/INFO/WARN/ERROR；无法识别时返回 DEBUG
 */
LogLevel nameToLevel(const std::string& name);

/*
 * @brief: 把等级变成固定的英文单词，写进日志行。
 * @param: level 这一条日志的等级
 * @retval: DEBUG、INFO、WARN、ERROR 之一；不认识的值返回 UNKNOWN
 */
const char* levelName(LogLevel level);

}  // namespace util

class Logger {
public: 
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    static Logger& getInstance();

    void init(LogLevel level = LogLevel::DEBUG, 
                const std::string& logFile = "/var/log/signcast/server.log", bool useConsole = true);

    LogLevel level() const { return m_level; }
    std::string logFile() const { return m_logFile; }
    bool console() const { return m_console; }
    bool initialize() const { return m_initialized; }

    /*
     * @brief: 按 printf 的格式写一行日志。整行是 [本地时间][等级]: 再跟一个制表符和内容，时间精确到毫秒。这条的级别比当前设置更低时直接丢掉。
     * @param: level 这条日志的级别，来自调用方。DEBUG 最低，ERROR 最高
     * @param: fmt 格式串，规则和 printf 一样，例如 "设备 %s 端口 %d"。调用方传入，不能是空指针
     * @param: ... 跟在格式串后面的值，个数和类型由 fmt 里的 % 决定
     */
    void log(LogLevel level, const char* fmt, ...)
#if defined(__GNUC__)
        /* 非静态成员里 this 占第 1 个位置，level 是第 2 个，fmt 是第 3 个。 */
        __attribute__((format(printf, 3, 4)))
#endif
        ;
private: 
    Logger() = default;
    ~Logger() = default;

    Logger(const LogLevel& level, const std::string& path, const bool& console);

private: 
    LogLevel    m_level;
    std::string m_logFile;
    bool        m_console; // 是否输出到控制台
    bool        m_initialized = false; // 是否已经初始化
    
    std::mutex  m_writeMtx;
};

}
}


#endif 