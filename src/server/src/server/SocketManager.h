#ifndef __SOCKET_MANAGER_H__
#define __SOCKET_MANAGER_H__

#include <algorithm>
#include <memory>

#include "../utils/FileDescription.h"

namespace signcast {
namespace server {

class ClientInfo {
public: 

private: 

};

class SocketManager {
public: 

    SocketManager(const SocketManager& ) = delete;
    SocketManager& operator=(const SocketManager& ) = delete;

    static SocketManager& getInstance();

    bool init(int port, int maxConnections);

    void handleNewClientConnecttion();

    int getSocketFd() const { return m_socketFd; }
    int getPort() const { return m_port; }
    int getMaxConnections() const { return m_maxConnections; }
private:
    SocketManager();
    ~SocketManager();

    int m_socketFd;
    int m_port; 
    int m_maxConnections;
    std::unique_ptr<signcast::utils::filedescription::FileDescription> m_socketFdManager;
};

}
}

#endif 