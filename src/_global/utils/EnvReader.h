#ifndef __ENV_READER_H__
#define __ENV_READER_H__

#include <cstdlib>
#include <string>

namespace signcast {
namespace utils {

class EnvReader {
public: 

    EnvReader(const EnvReader&) = delete;
    EnvReader operator=(const EnvReader&) = delete;

    static EnvReader& getInstance();

    static const char* getEnvValue(const char* key);

private: 
    EnvReader() = default;
    ~EnvReader() = default;
};

}
}

#endif 
