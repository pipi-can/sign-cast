#ifndef __SOCKET_MANAGER_H__
#define __SOCKET_MANAGER_H__

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <string>

#include "../../../_global/utils/FileDescription.h"

namespace signcast {
namespace server {

class RingBuffer {
public:
    RingBuffer() = delete; // 必须传入容量

    // 传入容量，构造一个环形缓冲区
    RingBuffer(int capacity);

    // 追加内容
    int append(const char* data, int len); 

    // 消费内容
    void consume(int len);
public: 
    int capacity;
    int len;
    char* buffer;
};

class ClientInfo {
public: 
    ClientInfo(int maxMessageLen) : m_ip(""), m_port(0), m_fd(-1), m_ringBuffer(new RingBuffer(maxMessageLen)) {};
    ~ClientInfo() = default;

    std::string getIp() { return this->m_ip; }
    uint16_t getPort() { return this->m_port; }
    int getFd() { return this->m_fd; }
    RingBuffer* getRingBuffer() { return this->m_ringBuffer; }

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

    RingBuffer* m_ringBuffer;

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