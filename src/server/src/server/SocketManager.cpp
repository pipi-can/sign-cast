#include "SocketManager.h"

#include <algorithm>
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
#include <arpa/inet.h>

#include "../../../_global/logger/Logger.h"
#include "EpollManager.h"
#include "../system/init.h"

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

            // collect client info
            int maxMessageLen = static_cast<int>(
                std::strtol(
                    signcast::system::Initializer::getInstance()
                        .getConfig("MAXMESSAGELEN").c_str(),
                    nullptr,
                    10
                )
            );
            std::unique_ptr<ClientInfo> client = std::make_unique<ClientInfo>(maxMessageLen);
            client->setPort(ntohs(clientInfo.sin_port));
            char ip[INET_ADDRSTRLEN] = {0};
            if (inet_ntop(AF_INET, &clientInfo.sin_addr, ip, sizeof(ip)) == nullptr) {
                Logger::getInstance().log(LogLevel::WARN, "get new client ip failed: %s", std::strerror(errno));
            } else {
                client->setIp(ip);
                Logger::getInstance().log(LogLevel::INFO, "get new client info success, ip: %s, port: %d", 
                    client->getIp().c_str(), client->getPort());
            }
            client->setFd(newClientFd); 

            if (!this->addNewClient(std::move(client))) {
                Logger::getInstance().log(LogLevel::ERROR, "add new client failed");
                EpollManager::getInstance().rmEvent(newClientFd);
            }
        }
    }
}

bool SocketManager::addNewClient(std::unique_ptr<ClientInfo> client) {
    if (this->m_fd2InfoMap.find(client->getFd()) != this->m_fd2InfoMap.end()) {
        Logger::getInstance().log(LogLevel::ERROR, "fd exist in map!!!");
        return false;
    } 
    auto [it, result] = this->m_fd2InfoMap.emplace(client->getFd(), std::move(client));
    return result;
}

bool SocketManager::isClientExist(int fd) {
    return this->m_fd2InfoMap.count(fd) != 0;
}

void SocketManager::handleClientMsg(int clientFd) {
    char buffer[4096] = {0};
    // ET的客户端消息必须全部读完，不然会漏掉
    while (true) {
        ssize_t bytesRead = recv(clientFd, buffer, sizeof(buffer) - 1, 0);
        if (bytesRead < 0) {
            // 异常情况
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                // recv end 
                break;
            } else {
                // 回收资源
                Logger::getInstance().log(LogLevel::WARN, "recv error, fd: %d", clientFd);
                if (removeClient(clientFd) == false) {
                    Logger::getInstance().log(LogLevel::ERROR, "remove client failed");
                }
                break;
            }
        } else if (bytesRead == 0) {
            // 客户端关闭，回收资源
            Logger::getInstance().log(LogLevel::INFO, "client close, ip: %s", 
                this->getIpByFd(clientFd).c_str());
            if (removeClient(clientFd) == false) {
                Logger::getInstance().log(LogLevel::ERROR, "remove client failed");
            }
            break;
        } else {
            // 正常收到消息，处理消息
            RingBuffer* targetBuffer = m_fd2InfoMap[clientFd]->getRingBuffer();
            int res = targetBuffer->append(buffer, bytesRead);
            if (res == -1) {
                Logger::getInstance().log(LogLevel::ERROR, "append message to ring buffer failed");
                continue;
            }

            // 要使用特殊字符边界作为解决TCP沾包的解决方法，使用'\n'，意味着json数据必须是紧凑的，不含有换行的
            while (true) {
                char* sep = (char*)memchr(targetBuffer->buffer, '\n', targetBuffer->len); // 找到这个换行符位置
                if (sep == nullptr) {
                    // 没有这个符号，说明这一段数据没有发送完成
                    break;
                }
                int msgLen = sep - targetBuffer->buffer; // 这一次信息长度
                int payloadLen = msgLen;
                if (msgLen > 0 && targetBuffer->buffer[msgLen - 1] == '\r') { // 兼容'/r/n'
                    payloadLen--;
                }
                if (payloadLen > 0) {
                    targetBuffer->buffer[payloadLen] = '\0';
                    // parseMessage(targetBuffer->buffer, clientFd); 
                }
                targetBuffer->consume(msgLen + 1); // 把'\n'也消费掉
            }

        }
    }
}

bool SocketManager::removeClient(int clientFd) {
    auto it = m_fd2InfoMap.find(clientFd);
    if (it == m_fd2InfoMap.end()) {
        return false;
    }

    EpollManager::getInstance().rmEvent(clientFd);
    m_fd2InfoMap.erase(it);
    return true;
}

std::string SocketManager::getIpByFd(int clientFd) {
    auto it = m_fd2InfoMap.find(clientFd);
    if (it == m_fd2InfoMap.end()) {
        return std::string("");
    }

    return it->second->getIp();
}

SocketManager::SocketManager() : m_socketFd(-1), m_port(-1), m_maxConnections(-1) {
    
}

SocketManager::~SocketManager() {
    
}

RingBuffer::RingBuffer(int capacity) : capacity(capacity), len(0), buffer(new char[capacity]) {}

int RingBuffer::append(const char *data, int len) { 
    if (len <= 0) {
        return -1; // 无效长度
    }
    if (len > capacity - this->len) {
        return -1; // 没有足够的空间
    }
    memcpy(buffer + this->len, data, len);
    this->len += len;
    buffer[this->len] = '\0'; // 保证字符串结尾
    return len;
}

void RingBuffer::consume(int len) {
    if (len <= 0 || len > this->len) {
        return;
    }
    this->len -= len;
    memmove(buffer, buffer + len, this->len);
    buffer[this->len] = '\0'; // 保证字符串结尾
}



} // namespace server
} // signcast
