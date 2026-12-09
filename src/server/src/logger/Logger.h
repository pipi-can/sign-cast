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

class Logger {
public: 
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    static Logger& getInstance(const LogLevel& level = LogLevel::DEBUG, 
                                const std::string& path = "", const bool& console = true);

    LogLevel level() const { return m_level; }
    std::string logFile() const { return m_logFile; }
    
private: 
    Logger() = default;
    ~Logger() = default;

    Logger(const LogLevel& level, const std::string& path, const bool& console);

private: 
    LogLevel    m_level;
    std::string m_logFile;
    bool        m_console;
    
    std::mutex  m_wirteMtx;
};

}
}


#endif 