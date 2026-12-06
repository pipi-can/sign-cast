#include "ServerConfig.h"

#include "json_line.h"

#include <cstdlib>
#include <stdexcept>

namespace signcast {

ServerConfig ServerConfig::load(const std::string& path) {
    char portText[16];
    char* parsedEnd = nullptr;
    long portNumber = 0;
    if (signcast_conf_get(path.c_str(), "port", portText, sizeof portText) != 0) {
        throw std::runtime_error("读不到 " + path + " 里的 port。格式是 port=8000，等号两边不要空格。");
    }
    portNumber = std::strtol(portText, &parsedEnd, 10);
    if (parsedEnd == portText || parsedEnd == nullptr || *parsedEnd != '\0' || portNumber < 1 ||
        portNumber > 65535) {
        throw std::runtime_error("读不到 " + path + " 里的 port。格式是 port=8000，等号两边不要空格。");
    }
    return ServerConfig(static_cast<int>(portNumber));
}

}  // namespace signcast
