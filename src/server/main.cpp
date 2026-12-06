/*
 * 协作块 3 的服务端入口。
 * 只负责读命令行、加载配置、启动 Server。监听和收发都在各个类里。
 */
#include "Server.h"
#include "ServerConfig.h"

#include <iostream>
#include <stdexcept>
#include <string>

/*
 * @brief: 启动服务端并一直运行。
 * @param: argc 参数个数，来自操作系统
 * @param: argv argv[1] 可选，是配置文件路径。不写就用当前目录的 server.conf
 * @retval: 0 正常离开；1 配置或监听失败；2 用法不对
 */
int main(int argc, char** argv) {
    std::string path = "server.conf";
    if (argc > 2) {
        std::cerr << "用法：signcast-server [配置文件]\n默认读取当前目录的 server.conf，里面写一行 port=8000\n";
        return 2;
    }
    if (argc == 2) {
        path = argv[1];
    }
    try {
        signcast::Server server(signcast::ServerConfig::load(path));
        return server.run();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
