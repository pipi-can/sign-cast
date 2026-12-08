#ifndef __CONFIG_READER_H__
#define __CONFIG_READER_H__

#include <string>
#include <vector>

namespace signcast {
namespace utils {

class ConfigItem {
public: 
    ConfigItem();
    ConfigItem(const std::string& configLine); 
    ConfigItem(const std::string& key, const std::string& value);
private: 
    std::string     m_key;
    std::string     m_value;
};

class ConfigReader {
public: 
    static std::vector<ConfigItem> extractConfigs(const std::string& path);

private: 
    static ConfigItem extractConfigByLine(const std::string& line);
};

}
}

#endif 