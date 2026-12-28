#ifndef __SOCKET_MANAGER_H__
#define __SOCKET_MANAGER_H__

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>

#include "../utils/FileDescription.h"

namespace signcast {
namespace server {

class RingBuffer {
public: 

public: 

};
class ClientInfo {
public: 
    ClientInfo() = default;
    ~ClientInfo() = default;

    std::string getIp() { return this->m_ip; }
    uint16_t getPort() { return this->m_port; }
    int getFd() { return this->m_fd; }

    void setIp(const std::string& ip) { this->m_ip = ip; }
    void setPort(uint16_t port) { this->m_port = port; }
    void setFd(int fd) { 
        this->m_fd = fd;
        m_fdManager = std::make_unique<utils::filedescription::FileDescription>(fd);
    }
private: 
    std::string m_ip;
    uint16_t    m_port;
    int         m_fd;
    std::unique_ptr<utils::filedescription::FileDescription> m_fdManager;
};

class SocketManager {
public: 

    SocketManager(const SocketManager& ) = delete;
    SocketManager& operator=(const SocketManager& ) = delete;

    static SocketManager& getInstance();

    bool init(int port, int maxConnections);

    void handleNewClientConnecttion();

    bool addNewClient(std::unique_ptr<ClientInfo> client);
    
    bool isClientExist(int fd);

    void handleClientMsg(int clientFd);

    bool removeClient(int clientFd);

    std::string getIpByFd(int clientFd);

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

    std::map<int, std::unique_ptr<ClientInfo>> m_fd2InfoMap;
};

}
}

#endif 