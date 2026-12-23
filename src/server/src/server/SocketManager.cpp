#include "SocketManager.h"

#include <asm-generic/errno-base.h>
#include <asm-generic/errno.h>
#include <asm-generic/socket.h>
#include <memory>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <string>
#include <netinet/in.h>
#include <sys/types.h>

#include "../logger/Logger.h"
#include "EpollManager.h"

using namespace signcast::logger;
using namespace signcast::utils::filedescription;
using namespace signcast::utils::filedescription::util;
using namespace signcast::logger;

namespace signcast {
namespace server {

SocketManager& SocketManager::getInstance() {
    static SocketManager instance;
    return instance;
}

bool SocketManager::init(int port, int maxConnections) {
    // 保证port 和 maxconnections合法
    this->m_port = port;
    this->m_maxConnections = maxConnections;
    m_socketFd = socket(AF_INET, SOCK_STREAM, 0);
    if (m_socketFd < 0) {
        Logger::getInstance().log(LogLevel::ERROR, "create socket failed: %s", std::strerror(errno));
        return false;
    }
    this->m_socketFdManager = std::make_unique<FileDescription>(this->m_socketFd); // 接管生命周期
    Logger::getInstance().log(LogLevel::INFO, "create socket success");

    int reuse = 1;
    int res = setsockopt(m_socketFd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    if (res == -1) {
        Logger::getInstance().log(LogLevel::WARN, "setsockopt failed");
    }

    struct sockaddr_in serverInfo;
    serverInfo.sin_addr.s_addr  = INADDR_ANY;
    serverInfo.sin_port         = htons(port);
    serverInfo.sin_family       = AF_INET;
    socklen_t sockLen           = sizeof(serverInfo);

    res = bind(m_socketFd, (struct sockaddr*)(&serverInfo), sockLen);
    if (res < 0) {
        Logger::getInstance().log(LogLevel::ERROR, "bind failed: %s", std::strerror(errno));
        return false;
    }
    Logger::getInstance().log(LogLevel::INFO, "bind success");

    res = listen(m_socketFd, maxConnections); 
    if (res < 0) {
        Logger::getInstance().log(LogLevel::ERROR, "listen failed: %s", std::strerror(errno));
        return false;
    }
    Logger::getInstance().log(LogLevel::INFO, "listen success");

    Logger::getInstance().log(LogLevel::INFO, "socket init success");
    return true;
}

void SocketManager::handleNewClientConnecttion() {
    struct sockaddr_in clientInfo;
    while (true) {
        memset(&clientInfo, 0, sizeof(clientInfo));
        socklen_t sockLen = sizeof(clientInfo);
        int newClientFd = accept(m_socketFd, (struct sockaddr*)(&clientInfo), &sockLen);
        if (newClientFd < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            } else {
                Logger::getInstance().log(LogLevel::ERROR, "accept new client failed: %s", std::strerror(errno));
                return ;
            }
        } else {
            Logger::getInstance().log(LogLevel::DEBUG, "accept new client success: %d", newClientFd);
            setNonBlock(newClientFd);
            EpollManager::getInstance().addEvent(newClientFd, EPOLLET | EPOLLIN);
        }
    }
}

SocketManager::SocketManager() : m_socketFd(-1), m_port(-1), m_maxConnections(-1) {
    
}

SocketManager::~SocketManager() {
    
}

} // server
} // signcast
