#ifndef __INIT_H__
#define __INIT_H__

#include <vector>
#include <string>
#include "../../../_global/utils/ConfigValidator.h"
#include "../../../_global/utils/ConfigReader.h"

namespace signcast {
namespace system {

struct VersionInfo {
    std::string appName;
    std::string version;
    std::string message;
};

class Initializer {
public:
    Initializer(const Initializer&) = delete;
    Initializer& operator=(const Initializer&) = delete;

    /*
     * @brief: 取得唯一的初始化对象。整个进程里始终是同一个。
     * @retval: 唯一的 Initializer
     */
    static Initializer& getInstance();

    /*
     * @brief: 读取环境变量里的配置文件路径。文件有效且配置项都合法时采用文件配置，否则保留默认配置。
     */
    void init();

    std::string findValue(const std::vector<std::string>& lines, const std::string& key);

    void loadDefaultConfig();

    void loadVersionMessage();

    void checkAndSwitchConfig(const std::vector<std::string>& lines);

    bool switchDefaultConfigValue(const std::string& key, const std::string& value);

    std::vector<signcast::utils::ConfigItem> defaultConfig() { return m_defaultConfig; }

    bool initLogger();

    bool initServer();

    std::string getConfig(const std::string& key);

    VersionInfo getVersionInfo() { return this->m_versionInfo; }
private:
    Initializer() = default;
    ~Initializer() = default;

    std::vector<signcast::utils::ConfigItem> m_defaultConfig;

    VersionInfo m_versionInfo;
};

}  // namespace system
}  // namespace signcast

#endif
