#include "ConfigReader.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <string>
#include <cstring>
#include <iostream>
#include <memory>
#include <unistd.h>
#include <filesystem>
#include <fcntl.h>
#include "FileDescription.h"

using namespace signcast::utils::filedescription;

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

namespace fileutil {
// 提取文件内容
std::unique_ptr<char[]> extractFileContent(const std::string& filePath) {
    std::unique_ptr<char[]> buf = std::make_unique<char[]>(kMaxFileSize);
    
    memset(buf.get(), 0, kMaxFileSize);

    int fd = open(filePath.c_str(), O_RDONLY);
    if (fd < 0) {
        std::cout << "[ExtractFileContent]: open file failed" << std::endl;
        return nullptr;
    }

    std::unique_ptr<FileDescription> fd_ptr = std::make_unique<FileDescription>(fd); // 让这个接管fd生命周期，自动管理

    int readBytes = read(fd, buf.get(), kMaxFileSize);
    if (readBytes < 0) {
        std::cout << "[ExtractFileContent]: read file content failed" << std::endl;
        return nullptr;
    }

    std::cout << "[ExtractFileConteng]: extract file content success" << std::endl;

    return buf;   
}

/*
 * @brief: 提取char*内容行，将无效行直接删掉，比如空行，对行进行trim
 * @param: const char* content, 文件解析的字符串原始内容
 * @retval: std::vector<const char*>, 分开的行
 */
std::vector<const char *> extractLinesByContent(const char *content) {
    const int len = strlen(content); 
    std::vector<const char*> ans;
    char* buffer = (char*)malloc(kMaxLineSize * sizeof(char));
    if (!buffer) {
        std::cout << "[ExtractLinesByContent]: alloc memory failed" << std::endl;
        return ans;
    }
    memset(buffer, 0, kMaxLineSize * sizeof(char));
    int pos = 0, cur = 0;
    auto pushContent = [=](std::vector<const char*>& data, char* buffer, int& pos) {
        if (pos == 0) {
            return ;
        }
        buffer[pos] = '\0';
        data.emplace_back(buffer); // 推进ans
        memset(buffer, 0, kMaxLineSize * sizeof(char));
        pos = 0;
    };
    while (cur < len) {
        if (content[cur] == ' ' || content[cur] == '\t') {
            // 空内容，跳过
            cur++;
            continue;
        }
        if (content[cur] == '#') {
            // 单行注释，直接把这行全部跳过
            while (content[cur] != '\0' && content[cur] != '\n') {
                cur++;
            }
            pushContent(ans, buffer, pos);
            cur++;
        } 
        if (content[cur] == '\n' || content[cur] == '\0') {
            // 读取一行完成了或者到了文件末尾了，这里已经不可能是注释了
            pushContent(ans, buffer, pos);
            cur++;
        } else {
            // 这里只可能是内容了
            buffer[pos++] = content[cur++];
        }
    }    

    free(buffer);
    buffer = nullptr;
    return ans;
}

bool isValidPath(const std::string& path, std::string& error, 
    bool isAbsolute, const std::string& suffix) {
    auto fail = [=](const std::string& err) -> std::string {
        return "invalid path: " + err;
    };
    if (path.empty()) {
        error = fail("path is empty");
        return false;
    }
    // 路径包含\0
    if (path.find('\0') != std::string::npos) {
        error = fail("path contains NULL");
        return false;
    }
    if (path.size() > kMaxValueSize) {
        error = fail("path is too long");
        return false;
    }

    try {
        std::filesystem::path p{std::string(path)};

        if (p.is_absolute() != isAbsolute) {
            error = fail("path fromat error");
            return false;
        }

        if (p.filename().empty()) {
            error = fail("path is empty");
            return false;
        }

        if (p.extension() != suffix) {
            error = fail("path suffix error");
            return false;
        }

    } catch (const std::filesystem::filesystem_error& e) {
        error = fail(e.what());
        return false;
    }

    error = "";
    return true;
}

} // namespace fileutil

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
