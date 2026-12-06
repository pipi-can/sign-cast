/*
 * 水平触发的 epoll。描述符上还有数据没读完时，下一次 wait 还会通知。
 * 只在服务端这一个线程里用。
 */
#ifndef SIGNCAST_EPOLL_H
#define SIGNCAST_EPOLL_H

#include "util/FileDescriptor.h"

#include <sys/epoll.h>

namespace signcast {

class Epoll {
public:
    /*
     * @brief: 创建一个 epoll。创建失败时抛出 std::runtime_error。
     */
    Epoll();

    /*
     * @brief: 关注某个描述符的可读事件。
     * @param: fileDescriptor 监听套接字、设备套接字或标准输入。调用方保证它还开着
     * @retval: true 加进去了；false 没加上
     */
    bool add(int fileDescriptor);

    /*
     * @brief: 不再关注这个描述符。描述符本身不关，关闭由 FileDescriptor 负责。
     * @param: fileDescriptor 之前 add 过的描述符
     */
    void remove(int fileDescriptor);

    /*
     * @brief: 等到至少有一个描述符可读，或被信号打断。
     * @param: events 调用方提供的数组，用来接收事件
     * @param: maxEventCount events 里最多能放几个
     * @retval: 事件个数；被信号打断或出错时是 -1，原因在 errno
     */
    int wait(struct epoll_event* events, int maxEventCount);

private:
    /* epoll_create 返回的描述符。析构时由 FileDescriptor 关闭。 */
    FileDescriptor m_fileDescriptor;
};

}  // namespace signcast

#endif
