#ifndef __EPOLL_MANAGER__
#define __EPOLL_MANAGER__

#include <memory>
#include "../../../_global/utils/FileDescription.h"

namespace signcast {
namespace server {

class EpollManager {
public: 

    EpollManager(const EpollManager&) = delete;
    EpollManager& operator=(const EpollManager&) = delete;

    static EpollManager& getInstance();

    int getEpollFd() const { return this->m_epollFd; }

    bool addEvent(int fd, uint32_t events); 

    bool rmEvent(int fd);

    void wait(int maxConnections);
private: 
    EpollManager();
    ~EpollManager();

    int m_epollFd = -1; // epoll 实例的 fd，由 m_epollFdManager 负责关闭

    std::unique_ptr<signcast::utils::filedescription::FileDescription> m_epollFdManager; // 自动管理
};

} // server 
} // signcast


#endif 