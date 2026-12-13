#include "init.h"
#include "../utils/EnvReader.h"
#include "../utils/ConfigReader.h"
#include <cstring>
#include <unistd.h>
#include <iostream>
#include <memory>

#include "../build/auto_gen/default_config.h" // 自动生成

using namespace signcast::utils;
using namespace signcast::utils::fileutil;

namespace signcast {
namespace system {

Initializer& Initializer::getInstance() {
    static Initializer instance;
    return instance;
}

void Initializer::init() {

    // 在这里加入默认配置读取，初始化覆盖这个默认配置即可
    loadDefaultConfig();

    static const char* serverConfigFile = EnvReader::getEnvValue("SERVER_CONFIG");

    if (serverConfigFile != nullptr && strlen(serverConfigFile) > 0) {
        if (access(serverConfigFile, F_OK) == 0) {
            // 这个路径存在，智能指针接管生命周期
            std::unique_ptr<char[]> fileContent = extractFileContent(serverConfigFile);

            if (!fileContent) {
                std::cout << "[Init]: cannot extract file content" << std::endl;
                return ;
            }

            // 有效的文件行内容，排除注释，空行，每一行都是key=value的行内容，禁止一行写多个！
            std::vector<const char*> lines = extractLinesByContent(fileContent.get());

            // 检测内容是否合理，合理的话采用文件配置，不合理采用默认配置

            // 检测 LOGLEVEL 配置项是否合法
            bool ans = false;
            char* value = new char[256]; // 存储配置值
            memset(value, 0, 256);
            ans = checkConfigByContent(lines, "LOGLEVEL", value, [=](const std::string& actualValue) -> bool {
                if (actualValue == "DEBUG" ||
                    actualValue == "INFO" ||
                    actualValue == "WARN" ||
                    actualValue == "ERROR") {
                    return true;
                }
                return false;
            });
            if (ans) { // LOGLEVEL合法
                switchDefaultConfigValue("LOGLEVEL", value);
            } else {
                std::cout << "[Init]: LOGLEVEL config is illegal, turn to default config" << std::endl;
            }

            // 检测LOGPATH配置项是否合法
            ans = false; 
            memset(value, 0, 256);
            ans = checkConfigByContent(lines, "LOGPATH", value, [=](const std::string& actualValue)-> bool {
                // 文件路径检查需要路径合法，不存在不重要，不存在自动创建
                
            }); 


        } else {
            std::cout << "[Init]: server.conf file donot exists, turn to default config" << std::endl;
        }
    }
}

bool Initializer::checkConfigByContent(const std::vector<const char *>& lines, const char *key, char* value, 
                            const std::function<bool(const std::string&)>& checker) {
    for (int i = 0; i < (int)lines.size(); i++) {
        ConfigItem item((std::string)lines[i]); // 利用构造函数解析配置项
        if (strcmp(item.key().c_str(), key) == 0) {
            // 找到配置项，需要确认是否合理
            if (checker(item.value())) {
                strcpy(value, item.value().c_str()); // 传出配置值
                return true;
            } else {
                return false;
            }
        }
    }
    return false;
}

void Initializer::loadDefaultConfig() {
    const char* defaultConfigContent = kDefaultConfig;

    std::vector<const char*> lines = extractLinesByContent(defaultConfigContent);

    for (int i = 0; i < (int)lines.size(); i++) {
        ConfigItem item((std::string)lines[i]);
        m_defaultConfig.emplace_back(item);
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

}  // namespace system
}  // namespace signcast
