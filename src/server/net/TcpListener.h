/*
 * 在所有网卡上监听一个 TCP 端口，等设备来连接。
 */
#ifndef SIGNCAST_TCP_LISTENER_H
#define SIGNCAST_TCP_LISTENER_H

#include "util/FileDescriptor.h"

namespace signcast {

class TcpListener {
public:
    /*
     * @brief: 绑定并开始监听。端口被占用或权限不够时抛出 std::runtime_error。
     * @param: port 配置文件里的端口，来自 ServerConfig
     */
    explicit TcpListener(int port);

    /*
     * @brief: 监听套接字，用来放进 epoll，也用来和别的描述符区分。
     * @retval: 监听描述符
     */
    int fileDescriptor() const { return m_fileDescriptor.descriptor(); }

    /*
     * @brief: 接受一台设备的连接。
     * @retval: 新的已连接套接字。这一轮没有新连接时，返回的对象 invalid
     */
    FileDescriptor acceptClient();

private:
    /* 正在监听的套接字。 */
    FileDescriptor m_fileDescriptor;
};

}  // namespace signcast

#endif
