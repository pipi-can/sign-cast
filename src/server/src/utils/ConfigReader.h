#ifndef __CONFIG_READER_H__
#define __CONFIG_READER_H__

#include <string>
#include <vector>
#include <cassert>

namespace signcast {
namespace utils {

class ConfigItem {
public: 
    ConfigItem();
    ConfigItem(const std::string& configLine); 
    ConfigItem(const std::string& key, const std::string& value);

    const std::string& key() { return m_key; }
    const std::string& value() { return m_value; }
private: 
    std::string     m_key;
    std::string     m_value;
};

class ConfigReader {
public: 

    static std::vector<ConfigItem> extractConfigs(const std::string& path);

    static int getInt(const std::vector<ConfigItem>& items, const std::string& key, 
                        int minValue, int maxValue, int defValue, bool* ok);

private: 
    static ConfigItem extractConfigByLine(const std::string& line);
};

}
}

#endif 