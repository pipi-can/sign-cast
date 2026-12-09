#include "EnvReader.h"

namespace signcast {
namespace utils {
    
EnvReader& EnvReader::getInstance() {
    static EnvReader instance;
    return instance;
}

const char* EnvReader::getEnvValue(const char* key) {
    if (key == nullptr) {
        return nullptr;
    }
    const char* result = std::getenv(key);
    if (result != nullptr && result[0] != '\0') {
        return result;
    } else {
        return nullptr;
    }
}

} // namespace Utils 
} // signcast