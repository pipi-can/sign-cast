/*
 * 一台已经连上的设备。负责把用户的一行 JSON 写给它，也负责读它发来的行并回复。
 * 同一时刻服务端只留一台。对象不能复制。
 */
#ifndef SIGNCAST_DEVICE_SESSION_H
#define SIGNCAST_DEVICE_SESSION_H

#include "util/FileDescriptor.h"

#include <optional>
#include <string>

struct JsonExchange;

namespace signcast {

class Epoll;

class DeviceSession {
public:
    /*
     * @brief: 收下一条新连接，并放进 epoll。没加上或内存不够时返回空。
     * @param: epoll 服务端的 epoll，生命周期必须长于本对象
     * @param: socket accept 得到的套接字，成功后所有权在返回的对象里
     * @retval: 有值表示这台设备已经在听；空表示这次连接作废，套接字已关闭
     */
    static std::optional<DeviceSession> open(Epoll& epoll, FileDescriptor socket);

    /*
     * @brief: 还连着就从 epoll 摘掉并关闭。不打印“设备已断开”，那是 close 的事。
     */
    ~DeviceSession();

    DeviceSession(const DeviceSession&) = delete;
    DeviceSession& operator=(const DeviceSession&) = delete;

    /*
     * @brief: 拿走另一台会话的连接。对方变成未连接。
     * @param: other 被掏空的会话
     */
    DeviceSession(DeviceSession&& other) noexcept;

    /*
     * @brief: 先关掉自己，再拿走对方的连接。
     * @param: other 被掏空的会话
     * @retval: 自己
     */
    DeviceSession& operator=(DeviceSession&& other) noexcept;

    /*
     * @brief: 套接字是否还开着。
     * @retval: true 还连着；false 已经关掉
     */
    bool connected() const { return m_fileDescriptor.valid(); }

    /*
     * @brief: 当前套接字。没连接时是 -1。用来和 epoll 事件里的描述符对比。
     * @retval: 描述符数值
     */
    int fileDescriptor() const { return m_fileDescriptor.descriptor(); }

    /*
     * @brief: 设备套接字可读。读一行就回复一行；对端断开时自己会关掉。
     */
    void onReadable();

    /*
     * @brief: 把用户输入的一行发给这台设备，并等它的回复。
     * @param: line 不含换行的一行，来自标准输入
     */
    void sendUserLine(const std::string& line);

    /*
     * @brief: 主动关掉这台设备。
     * @param: announceSendFail true 表示如果自己还在等回复，要补一句“发送失败：没有连接”
     */
    void close(bool announceSendFail);

private:
    /*
     * @brief: 接管已经放进 epoll 的套接字和收发状态。只给 open 用。
     * @param: epoll 服务端的 epoll
     * @param: socket 已连接套接字
     * @param: messageExchange json_exchange_new 的结果，所有权转到本对象
     */
    DeviceSession(Epoll& epoll, FileDescriptor socket, JsonExchange* messageExchange);

    /* 服务端的 epoll。不拥有它，对象销毁前它必须还活着。 */
    Epoll* m_epoll = nullptr;
    /* 这台设备的套接字。 */
    FileDescriptor m_fileDescriptor;
    /* 这一台设备的收发状态。析构时释放。 */
    JsonExchange* m_messageExchange = nullptr;
};

}  // namespace signcast

#endif
