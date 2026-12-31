#include "Server.h"
#include "SocketManager.h"

#include <asm-generic/errno-base.h>
#include <unistd.h>
#include <sys/epoll.h>
#include <sys/types.h>

#include "../../../_global/utils/FileDescription.h"

using namespace signcast::utils::filedescription::util;
namespace signcast {
namespace server {

Server& Server::getInstance() {
    static Server instance;
    return instance;
}

void Server::init(int maxConnections, int port) {
    this->m_maxConnections = maxConnections;
    this->m_port = port;

    // Epoll已经在构造函数初始化完成了
    m_socket.init(this->m_port, this->m_maxConnections);
}

void Server::run() {
    setNonBlock(m_socket.getSocketFd());
    m_epoll.addEvent(m_socket.getSocketFd(), EPOLLIN | EPOLLET); // 边沿触发
    m_epoll.wait(this->m_maxConnections);
}

Server::Server() : m_epoll(EpollManager::getInstance()), 
    m_socket(SocketManager::getInstance()) {
}

Server::~Server() {
}

} // server
} // signcast 