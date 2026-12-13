#ifndef __INIT_H__
#define __INIT_H__

#include <vector>
#include <functional>
#include <string>
#include <vector>
#include "../utils/ConfigReader.h"

using namespace signcast::utils;

namespace signcast {
namespace system {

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

    /*
     * @brief: 在有效配置行里查找 key。找到后把等号右边的值交给 checker 判断。
     * @param: lines 从配置文件提取出的有效行，来自 extractLinesByContent，每行是 key=value
     * @param: key 要查找的配置项名字，调用方传入，按字符串完全相等匹配
     * @param: checker 这一项的判断逻辑，调用方传入。接收配置值，合法返回 true
     * @retval: 找到这一项且 checker 认为合法时返回 true。缺这项或值不合法时返回 false
     */
    bool checkConfigByContent(const std::vector<const char*>& lines, const char* key, char* value, 
                              const std::function<bool(const std::string&)>& checker);

    void loadDefaultConfig();

    bool switchDefaultConfigValue(const std::string& key, const std::string& value);

    std::vector<ConfigItem> defaultConfig() { return m_defaultConfig; }

private:
    Initializer() = default;
    ~Initializer() = default;

    std::vector<ConfigItem> m_defaultConfig;
};

}  // namespace system
}  // namespace signcast

#endif
