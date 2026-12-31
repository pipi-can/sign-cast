#include "EpollManager.h"

#include <memory>
#include <sys/epoll.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <string>

#include "SocketManager.h"

#include "../../../_global/logger/Logger.h"

using namespace signcast::utils::filedescription;
using namespace signcast::logger;
using namespace signcast::utils::filedescription::util;
namespace signcast {
namespace server {

EpollManager& EpollManager::getInstance() {
    static EpollManager instance;
    return instance;
}

bool EpollManager::addEvent(int fd, uint32_t events) {
    if (isNonBlock(fd)) { // 未开启非阻塞就开启
        setNonBlock(fd);
    }
    struct epoll_event ev;
    ev.events = events;
    ev.data.fd = fd;

    if (epoll_ctl(m_epollFd, EPOLL_CTL_ADD, fd, &ev) == -1) {
        return false;
    } else {
        return true;
    }
}

bool EpollManager::rmEvent(int fd) {
    if (epoll_ctl(m_epollFd, EPOLL_CTL_DEL, fd, nullptr) == -1) {
        return false;
    }
    return true;
}

void EpollManager::wait(int maxConnections) {
    struct epoll_event events[maxConnections];

    while (1) {
        int readyFds = epoll_wait(m_epollFd, events, maxConnections, -1);
        if (readyFds == -1) {
            if (errno == EINTR) {
                continue;
            } else {
                Logger::getInstance().log(LogLevel::ERROR, "epoll_wait failed: %s", std::strerror(errno));
                return ;
            }
        } else {
            Logger::getInstance().log(LogLevel::INFO, "%d events recieved", readyFds);
            for (int i = 0; i < readyFds; i++) {
                struct epoll_event& ev = events[i];
                int fd = ev.data.fd;
                if (fd == -1) {
                    Logger::getInstance().log(LogLevel::WARN, "invalid fd");
                    continue;
                } else {
                    // events come on
                    if (fd == SocketManager::getInstance().getSocketFd()) {
                        SocketManager::getInstance().handleNewClientConnecttion();
                    } else if (SocketManager::getInstance().isClientExist(fd)) {
                        SocketManager::getInstance().handleClientMsg(fd);
                    }
                }
            }
        }
    }
}

EpollManager::EpollManager() : m_epollFd(-1) {
    // EPOLL_CLOEXEC：exec 新程序时不把 epoll fd 泄漏给子进程
    m_epollFd = epoll_create1(EPOLL_CLOEXEC);
    if (m_epollFd < 0) {
        throw std::runtime_error(
            std::string("EpollManager: epoll_create1 failed: ") + std::strerror(errno));
    }
    this->m_epollFdManager = std::make_unique<FileDescription>(m_epollFd); // 接管生命周期
}

EpollManager::~EpollManager() { }

} // server
} // signcast
