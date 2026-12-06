#include "Epoll.h"

#include <cstring>
#include <stdexcept>

namespace signcast {

Epoll::Epoll() : m_fileDescriptor(::epoll_create1(0)) {
    if (!m_fileDescriptor.valid()) {
        throw std::runtime_error("准备监听失败。");
    }
}

bool Epoll::add(int fileDescriptor) {
    struct epoll_event event;
    std::memset(&event, 0, sizeof event);
    event.events = EPOLLIN;
    event.data.fd = fileDescriptor;
    return ::epoll_ctl(m_fileDescriptor.descriptor(), EPOLL_CTL_ADD, fileDescriptor, &event) == 0;
}

void Epoll::remove(int fileDescriptor) {
    ::epoll_ctl(m_fileDescriptor.descriptor(), EPOLL_CTL_DEL, fileDescriptor, nullptr);
}

int Epoll::wait(struct epoll_event* events, int maxEventCount) {
    return ::epoll_wait(m_fileDescriptor.descriptor(), events, maxEventCount, -1);
}

}  // namespace signcast
