#include "EpollManager.h"

#include <memory>
#include <sys/epoll.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <string>

using namespace signcast::utils::filedescription;
namespace signcast {
namespace server {

EpollManager& EpollManager::getInstance() {
    static EpollManager instance;
    return instance;
}

bool EpollManager::addEvent(int fd, uint32_t events) {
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

void EpollManager::wait() {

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
