#include "./server/Server.h"
#include "system/init.h"

int main(int argc, const char* argv[]) {
    signcast::system::Initializer::getInstance().init();

    signcast::server::Server::getInstance().run(); // 开始运行
    return 0;
}
