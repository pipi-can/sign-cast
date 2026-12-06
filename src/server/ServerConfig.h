/*
 * 从 server.conf 读出监听端口。全程序只在这里把端口从文字变成数字。
 */
#ifndef SIGNCAST_SERVER_CONFIG_H
#define SIGNCAST_SERVER_CONFIG_H

#include <string>

namespace signcast {

class ServerConfig {
public:
    /*
     * @brief: 读取配置文件里的 port。格式必须是 port=8000，等号两边不能有空格。
     * @param: path 配置文件路径。来自命令行；用户没写时由 main 传入 server.conf
     * @retval: 读到的配置。文件打不开或端口不合法时抛出 std::runtime_error
     */
    static ServerConfig load(const std::string& path);

    /*
     * @brief: 配置里的监听端口。
     * @retval: 1 到 65535 的端口号
     */
    int port() const { return m_port; }

private:
    /*
     * @brief: 保存一个已经检查过的端口。外部用 load，不要直接构造。
     * @param: port 合法端口，来自 load
     */
    explicit ServerConfig(int port) : m_port(port) {}

    /* 已经检查过的监听端口。 */
    int m_port;
};

}  // namespace signcast

#endif
