#ifndef __CONFIG_VALIDATOR__
#define __CONFIG_VALIDATOR__

#include <string>
namespace signcast {
namespace utils {

namespace configvalidator {

class ConfigValidator {
public: 
    virtual ~ConfigValidator() = default;

    explicit ConfigValidator(const std::string& key): m_key(key) {}

    const std::string& getKey() const { return m_key; }
    
    // 校验配置值是否合法。合法返回 true，否则返回 false。
    virtual bool check(const std::string& value) = 0;

private: 
    std::string m_key;
};

// LOGLEVEL：只能是 DEBUG / INFO / WARN / ERROR
class LogLevelValidator: public ConfigValidator {
public: 
    LogLevelValidator() : ConfigValidator("LOGLEVEL") {}
    
    bool check(const std::string& value) override;
};

// LOGPATH：必须是绝对路径且后缀为 .log
class LogPathValidator: public ConfigValidator {
public:
    LogPathValidator() : ConfigValidator("LOGPATH") {}

    bool check(const std::string& value) override;
};

// USECONSOLE：只能是 true / false（不区分大小写）
class UseConsoleValidator: public ConfigValidator {
public: 
    UseConsoleValidator() : ConfigValidator("USECONSOLE") {}

    bool check(const std::string& value) override;
}; 

// PORT：必须是 [10001, 65535] 范围内的整数
class PortValidator: public ConfigValidator {
public: 
    PortValidator() : ConfigValidator("PORT") {}

    bool check(const std::string& value) override;
};

// MAXCONNECTIONS: 服务端最大链接数，是个正整数就行了
class MaxConnectionsValidator: public ConfigValidator {
public: 
    MaxConnectionsValidator(): ConfigValidator("MAXCONNECTIONS") {}

    bool check(const std::string& value) override;
};

// MAXMESSAGELEN: 服务端最大消息长度，是个正整数就行了
class MaxMessageLenValidator: public ConfigValidator {
public:
    MaxMessageLenValidator(): ConfigValidator("MAXMESSAGELEN") {}

    bool check(const std::string& value) override;
};

}; // configvalidator

} // utils
} // signcast

#endif 