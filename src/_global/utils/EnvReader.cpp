#include "EnvReader.h"
#include "../logger/Logger.h"
#include <iostream>
namespace signcast {
namespace utils {

EnvReader& EnvReader::getInstance() {
    static EnvReader instance;
    return instance;
}

const char* EnvReader::getEnvValue(const char* key) {
    if (key == nullptr) {
        std::cout << "[EnvReader]: Env key is invalid! getEnvValue failed!" << std::endl;
        return nullptr;
    }
    const char* result = std::getenv(key);
    if (result != nullptr && result[0] != '\0') {
        std::cout << "[EnvReader]: get Env " << key << " success, value: " << result << std::endl; 
        return result;
    } else {
        std::cout << "[EnvReader]: get Env " << key << " failed!" << std::endl;
        return nullptr;
    }
}

} // namespace Utils 
} // signcast