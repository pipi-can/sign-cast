#include "init.h"
#include "../utils/EnvReader.h"
#include "../logger/Logger.h"
#include <cstring>
#include <unistd.h>
#include <iostream>
#include <memory>

#include "../../build/auto_gen/default_config.h" // 自动生成

using namespace signcast::utils;
using namespace signcast::utils::fileutil;
using namespace signcast::utils::configvalidator;

using namespace signcast::logger;

namespace signcast {
namespace system {

Initializer& Initializer::getInstance() {
    static Initializer instance;
    return instance;
}

void Initializer::init() {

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
    initLogger();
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

void Initializer::checkAndSwitchConfig(const std::vector<std::string>& lines) {
    // 检测 LOGLEVEL 配置项是否合法
    LogLevelValidator llv;
    LogPathValidator lpv;
    UseConsoleValidator ucv;
    PortValidator pv;
    ConfigValidator* validators[] = {&llv, &lpv, &ucv, &pv};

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

void Initializer::initLogger() {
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
