#ifndef __SERVER_H__
#define __SERVER_H__

#include "EpollManager.h"
#include "SocketManager.h"

namespace signcast {
namespace server {

class Server {
public: 
    
    static Server& getInstance();

    void init(int maxConnections, int port);

    void run();
private:
    Server();
    ~Server(); 

private:
    int     m_maxConnections;   // 最大连接的客户端+设备端总数
    int     m_port;             // 开启的端口号
    EpollManager&   m_epoll; 
    SocketManager&  m_socket; 
}; 

}
} // signcast

#endif 