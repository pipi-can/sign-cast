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
 * @brief: 提取配置文本里的有效行，去掉空行、注释和每行首尾空白。
 * @param: content 以 '\0' 结尾的配置文本
 * @retval: 有效配置行，每行形如 key=value。返回的字符串各自持有内存，调用方无需再管理缓冲
 */
std::vector<std::string> extractLinesByContent(const char* content) {
    std::vector<std::string> lines;
    if (content == nullptr) {
        return lines;
    }

    std::string current;
    auto pushLine = [&]() {
        const std::string line = trim(current);
        current.clear();
        if (line.empty() || line[0] == '#') {
            return;
        }
        lines.emplace_back(line);
    };

    for (const char* p = content; *p != '\0'; ++p) {
        if (*p == '\n') {
            pushLine();
        } else if (*p == '\r') {
            // 忽略 Windows 换行里的 \r
        } else if (*p == '#') {
            // 注释到行尾，丢弃 '#' 之后的内容
            while (*(p + 1) != '\0' && *(p + 1) != '\n') {
                ++p;
            }
            pushLine();
        } else {
            current.push_back(*p);
        }
    }
    pushLine();
    return lines;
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
