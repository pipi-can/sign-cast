/*
 * 服务端主循环。把配置、监听、epoll、标准输入和最多一台设备串在一起。
 * 所有套接字事件都在这一个线程里处理。
 */
#ifndef SIGNCAST_SERVER_H
#define SIGNCAST_SERVER_H

#include "DeviceSession.h"
#include "ServerConfig.h"
#include "net/Epoll.h"
#include "net/TcpListener.h"
#include "util/LineBuffer.h"

#include <optional>
#include <string>

namespace signcast {

class Server {
public:
    /*
     * @brief: 按配置开始监听，并把监听套接字和标准输入放进 epoll。
     * @param: config 已经读好的端口，来自 ServerConfig::load
     */
    explicit Server(ServerConfig config);

    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;

    /*
     * @brief: 一直处理连接和收发，直到 epoll 出错。
     * @retval: 0 正常离开
     */
    int run();

private:
    /*
     * @brief: 接受一台设备。已经有设备时，新连接直接关掉。
     */
    void acceptDevice();

    /*
     * @brief: 读标准输入，凑成一行就尝试发给当前设备。
     */
    void readStdin();

    /*
     * @brief: 处理用户的一行。没有设备时告诉用户发送失败。
     * @param: line 不含换行的一行，来自标准输入缓冲
     */
    void dispatchLine(const std::string& line);

    /*
     * @brief: 设备已经断开时丢掉会话对象，好接下一台。
     */
    void dropIfClosed();

    /* 启动时读好的端口配置。 */
    ServerConfig m_config;
    /* 本线程唯一的 epoll。 */
    Epoll m_epoll;
    /* 等设备连上来的监听套接字。 */
    TcpListener m_listener;
    /* 把标准输入切成一行一行。 */
    LineBuffer m_stdinLines;
    /* 当前这台设备。空表示还没有设备，或上一台已经清掉。 */
    std::optional<DeviceSession> m_device;
    /* true 表示还在读标准输入。读到结尾或出错后变成 false。 */
    bool m_readingStdin = true;
};

}  // namespace signcast

#endif
