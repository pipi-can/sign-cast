#include "init.h"
#include "../../../_global/utils/EnvReader.h"
#include "../../../_global/logger/Logger.h"
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <iostream>
#include <memory>
#include "../server/Server.h"

#include "../../build/auto_gen/default_config.h" // 自动生成

using namespace signcast::utils;
using namespace signcast::utils::fileutil;
using namespace signcast::utils::configvalidator;

using namespace signcast::logger;

using namespace signcast::server;

namespace signcast {
namespace system {

Initializer& Initializer::getInstance() {
    static Initializer instance;
    return instance;
}

void Initializer::init() {

    loadVersionMessage(); 
    // 在这里加入默认配置读取，初始化覆盖这个默认配置即可
    loadDefaultConfig();

    // 从环境变量读取配置文件路径
    static const char* serverConfigFile = EnvReader::getEnvValue("SERVER_CONFIG");

    if (serverConfigFile != nullptr && strlen(serverConfigFile) > 0) {
        if (access(serverConfigFile, F_OK) == 0) {
            // 这个路径存在，智能指针接管生命周期，配置文件有效
            std::unique_ptr<char[]> fileContent = extractFileContent(serverConfigFile);

            if (!fileContent) {
                std::cout << "[Init]: cannot extract file content" << std::endl;
            } else {
                // 有效的文件行内容，排除注释，空行，每一行都是key=value的行内容，禁止一行写多个！
                std::vector<std::string> lines = extractLinesByContent(fileContent.get());

                // 检测内容是否合理，合理的话采用文件配置，不合理采用默认配置
                checkAndSwitchConfig(lines);
            }
            
        } else {
            // 这个路径不存在
            std::cout << "[Init]: server.conf file donot exists, turn to default config" << std::endl;
        }
    }

    // 初始化Logger
    bool initRes = initLogger();
    if (initRes) {
        logger::Logger::getInstance().log(logger::INFO, "init logger success");
    }

    // 初始化服务器
    initRes = initServer();
    if (initRes) {
        logger::Logger::getInstance().log(logger::INFO, "init server success");
    }
}

std::string Initializer::findValue(const std::vector<std::string>& lines, const std::string& key) {
    for (int i = 0; i < (int)lines.size(); i++) {
        ConfigItem item(lines[i]);
        if (item.key() == key) {
            return item.value();
        }
    }
    return std::string();
}

void Initializer::loadDefaultConfig() {
    const char* defaultConfigContent = kDefaultConfig; // makefile自动生成这个默认配置

    m_defaultConfig.clear(); // 先清空
    // 默认配置内容
    std::vector<std::string> lines = extractLinesByContent(defaultConfigContent);

    for (int i = 0; i < (int)lines.size(); i++) {
        ConfigItem item(lines[i]);
        m_defaultConfig.emplace_back(item);
    }
}

void Initializer::loadVersionMessage() {

}

void Initializer::checkAndSwitchConfig(const std::vector<std::string>& lines) {
    // 检测 所有 配置项是否合法
    LogLevelValidator llv;
    LogPathValidator lpv;
    UseConsoleValidator ucv;
    PortValidator pv;
    MaxConnectionsValidator mcv;
    MaxMessageLenValidator mmlv;
    ConfigValidator* validators[] = {&llv, &lpv, &ucv, &pv, &mcv, &mmlv};

    for (auto* validator : validators) {
        std::string value = findValue(lines, validator->getKey());
        if (validator->check(value)) {
            switchDefaultConfigValue(validator->getKey(), value);
        }
    }
}

bool Initializer::switchDefaultConfigValue(const std::string &key,
                                           const std::string &value) {
    for (int i = 0; i < (int)m_defaultConfig.size(); i++) {
        if (m_defaultConfig[i].key() == key) { // 找到对应的配置项，修改值
            m_defaultConfig[i].setValue(value);
            return true;
        }
    }
    return false;
}

bool Initializer::initLogger() {
    LogLevel level = signcast::logger::util::nameToLevel(getConfig("LOGLEVEL"));
    const std::string logPath = getConfig("LOGPATH");
    auto equalsIgnoreCase = [](std::string_view a, std::string_view b) {
        if (a.size() != b.size()) {
            return false;
        }
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (std::tolower(static_cast<unsigned char>(a[i])) !=
                std::tolower(static_cast<unsigned char>(b[i]))) {
                return false;
            }
        }
        return true;
    };
    const bool useConsole = equalsIgnoreCase(getConfig("USECONSOLE"), "true");
    Logger::getInstance().init(level, logPath, useConsole);
    return true;
}

bool Initializer::initServer() {
    std::string strMaxConn = getConfig("MAXCONNECTIONS");
    std::string strPort = getConfig("PORT");
    errno = 0;
    char* end = nullptr;
    // 获取最大连接数配置项
    long maxConnections = std::strtol(strMaxConn.c_str(), &end, 10);
    if (errno == ERANGE || end == strMaxConn.c_str() || *end != '\0') {
        Logger::getInstance().log(LogLevel::ERROR, "MAXCONNECTIONS config invalid, value: %s", strMaxConn.c_str());
        return false;
    }
    errno = 0;
    end = nullptr;
    // 获取端口配置项
    long port = std::strtol(strPort.c_str(), &end, 10);
    if (errno == ERANGE || end == strPort.c_str() || *end != '\0') {
        Logger::getInstance().log(LogLevel::ERROR, "PORT config invalid, value: %s", strPort.c_str());
        return false;
    }

    server::Server::getInstance().init(static_cast<int>(maxConnections), static_cast<int>(port));
    return true;
}

std::string Initializer::getConfig(const std::string& key) {
    for (int i = 0; i < m_defaultConfig.size(); i++) {
        if(m_defaultConfig[i].key() == key) {
            return m_defaultConfig[i].value();
        }
    }
    return std::string();
}

}  // namespace system
}  // namespace signcast
