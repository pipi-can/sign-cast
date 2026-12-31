#ifndef __CONFIG_READER_H__
#define __CONFIG_READER_H__

#include <string>
#include <vector>
#include <cassert>
#include <memory>
#include <vector>
#include <string_view>
namespace signcast {
namespace utils {

namespace fileutil {
const int kMaxFileSize  = 4096;
const int kMaxLineSize  = 512; // 最大的行字节数目
const int kMaxValueSize = 256; 
const int kMaxKeySize   = 256; // key和value最大只能256个字节，当然不可能会超过的
// 提取文件内容
std::unique_ptr<char[]> extractFileContent(const std::string& filePath);

// 提取原始字符串内容变成行，去掉空行和注释，每行形如 key=value
std::vector<std::string> extractLinesByContent(const char* content);

// 检查一个字符串是否是合规的文件路径，不要求文件必须存在
bool isValidPath(const std::string& path, std::string& error, bool isAbsolute = true, 
    const std::string& suffix = "");
} // namespace fileutil

class ConfigItem {
public: 
    ConfigItem();
    ConfigItem(const std::string& configLine); 
    ConfigItem(const std::string& key, const std::string& value);

    const std::string& key() { return m_key; }
    const std::string& value() { return m_value; }

    void setValue(const std::string& newValue) { this->m_value = newValue; }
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