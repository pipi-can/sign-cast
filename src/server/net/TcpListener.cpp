#include "TcpListener.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <cstring>
#include <stdexcept>
#include <string>

namespace signcast {

TcpListener::TcpListener(int port) {
    FileDescriptor listeningSocket(::socket(AF_INET, SOCK_STREAM, 0));
    int reuseAddress = 1;
    struct sockaddr_in bindAddress;
    if (!listeningSocket.valid()) {
        throw std::runtime_error("监听端口 " + std::to_string(port) + " 失败。");
    }
    ::setsockopt(listeningSocket.descriptor(), SOL_SOCKET, SO_REUSEADDR, &reuseAddress,
                 sizeof reuseAddress);
    std::memset(&bindAddress, 0, sizeof bindAddress);
    bindAddress.sin_family = AF_INET;
    bindAddress.sin_port = htons(static_cast<unsigned short>(port));
    bindAddress.sin_addr.s_addr = htonl(INADDR_ANY);
    if (::bind(listeningSocket.descriptor(), reinterpret_cast<struct sockaddr*>(&bindAddress),
               sizeof bindAddress) != 0 ||
        ::listen(listeningSocket.descriptor(), 16) != 0) {
        throw std::runtime_error("监听端口 " + std::to_string(port) + " 失败。");
    }
    m_fileDescriptor = std::move(listeningSocket);
}

FileDescriptor TcpListener::acceptClient() {
    const int clientSocket = ::accept(m_fileDescriptor.descriptor(), nullptr, nullptr);
    if (clientSocket < 0) {
        return FileDescriptor();
    }
    return FileDescriptor(clientSocket);
}

}  // namespace signcast
