#include "ConfigReader.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <string>

namespace signcast {
namespace utils {
namespace {

// 判断一个字符是否不是空白，供 trim 使用。
bool isNotSpace(unsigned char ch) {
    return std::isspace(ch) == 0;
}

// 去掉首尾空白；全是空白时返回空字符串。
std::string trim(const std::string& text) {
    auto begin = std::find_if(text.begin(), text.end(), isNotSpace);
    auto end = std::find_if(text.rbegin(), text.rend(), isNotSpace).base();
    if (begin >= end) {
        return std::string();
    }
    return std::string(begin, end);
}

}  // namespace

ConfigItem::ConfigItem(): m_key("null"), m_value("null") {};

/*
 * 从一行 "KEY=VALUE" 解析一项配置。
 * 没有等号时 m_key 留空，extractConfigs 会跳过这种行。
 */
ConfigItem::ConfigItem(const std::string& configLine) {
    const std::size_t equalSign = configLine.find('=');
    if (equalSign == std::string::npos) {
        return;
    }
    m_key = trim(configLine.substr(0, equalSign));
    m_value = trim(configLine.substr(equalSign + 1));
}

ConfigItem::ConfigItem(const std::string& key, const std::string& value)
    : m_key(key), m_value(value) {}

/*
 * 读取整个配置文件。
 * 空行和 # 开头的行跳过；重复的键由调用方按自己的顺序决定谁覆盖谁。
 * 文件打不开时返回空列表，调用方使用代码里的默认值。
 */
std::vector<ConfigItem> ConfigReader::extractConfigs(const std::string& path) {
    std::vector<ConfigItem> items;
    std::ifstream file(path);
    if (!file) {
        return items;
    }

    std::string line;
    while (std::getline(file, line)) {
        // 预处理
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        const std::string content = trim(line);
        if (content.empty() || content[0] == '#') {
            continue;
        }
        if (content.find('=') == std::string::npos) {
            continue;
        }
        items.emplace_back(ConfigReader::extractConfigByLine(content));
    }
    return items;
}

// 从配置项读取key对应的value转换成int
int ConfigReader::getInt(const std::vector<ConfigItem>& items, const std::string& key, 
                        int minValue, int maxValue, int defValue, bool* ok) {
    
}


// 把一行非空、非注释文本转成一项配置。
ConfigItem ConfigReader::extractConfigByLine(const std::string& line) {
    return ConfigItem(line);
}

}  // namespace utils
}  // namespace signcast
