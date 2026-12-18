#include "Server.h"

#include <asm-generic/errno-base.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <sys/types.h>

namespace signcast {
namespace server {

Server& Server::getInstance() {
    static Server instance;
    return instance;
}

void Server::init(int maxConnections, int port) {
    this->m_maxConnections = maxConnections;
    this->m_port = port;
}

void Server::run() {
    
}

Server::Server() : m_epoll(EpollManager::getInstance()) {
}

Server::~Server() {
}

} // server
} // signcast 