#include "ConfigValidator.h"
#include "ConfigReader.h"

#include <cctype>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <iostream>
#include <string>

namespace signcast {
namespace utils {
namespace configvalidator {

using namespace signcast::utils::fileutil;

bool LogLevelValidator::check(const std::string& value) {
    return value == "DEBUG" ||
           value == "INFO" ||
           value == "WARN" ||
           value == "ERROR";
}

bool LogPathValidator::check(const std::string& value) {
    std::string error;
    if (isValidPath(value, error, true, ".log")) {
        return true;
    }
    std::cout << "[LogPathValidator]: check LOGPATH failed: " << error << std::endl;
    return false;
}

bool UseConsoleValidator::check(const std::string& value) {
    std::string lower;
    lower.reserve(value.size());
    for (unsigned char ch : value) {
        lower.push_back(static_cast<char>(std::tolower(ch)));
    }
    return lower == "true" || lower == "false";
}

bool PortValidator::check(const std::string& value) {
    if (value.empty()) {
        return false;
    }
    char* end = nullptr;
    const long port = std::strtol(value.c_str(), &end, 10);
    if (end == value.c_str() || *end != '\0') {
        return false;
    }
    return port >= 10001 && port <= 65535;
}

bool MaxConnectionsValidator::check(const std::string& value) {
    if (value.empty()) {
        return false;
    }
    // 只接受纯数字，避免 "10abc"、"+10"、"-1" 这类值
    for (unsigned char ch : value) {
        if (!std::isdigit(ch)) {
            return false;
        }
    }
    errno = 0;
    char* end = nullptr;
    const long count = std::strtol(value.c_str(), &end, 10);
    if (errno == ERANGE || end == value.c_str() || *end != '\0') {
        return false;
    }
    // 不大于 int 上限，大于0
    return count >= 1 && count <= INT_MAX;
}

bool MaxMessageLenValidator::check(const std::string &value) { 
    if (value.empty()) {
        return false;
    }
    // 只接受纯数字，避免 "10abc"、"+10"、"-1" 这类值
    for (unsigned char ch : value) {
        if (!std::isdigit(ch)) {
            return false;
        }
    }
    errno = 0;
    char* end = nullptr;
    const long len = std::strtol(value.c_str(), &end, 10);
    if (errno == ERANGE || end == value.c_str() || *end != '\0') {
        return false;
    }
    // 不大于 int 上限，大于0
    return len >= 1 && len <= INT_MAX;
}

} // namespace configvalidator
}  // namespace utils
}  // namespace signcast
