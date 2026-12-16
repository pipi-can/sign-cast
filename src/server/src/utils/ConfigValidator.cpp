#include "ConfigValidator.h"
#include "ConfigReader.h"

#include <cctype>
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

}  // namespace configvalidator
}  // namespace utils
}  // namespace signcast
