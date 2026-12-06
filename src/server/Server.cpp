#include "Server.h"

#include "util/Console.h"

#include <sys/epoll.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <csignal>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace signcast {

Server::Server(ServerConfig config)
    : m_config(std::move(config)), m_epoll(), m_listener(m_config.port()), m_stdinLines() {
    /* 对端先断开时，write 要返回错误，不能把进程杀掉，否则用户看不到发送失败。 */
    std::signal(SIGPIPE, SIG_IGN);
    if (!m_epoll.add(m_listener.fileDescriptor()) || !m_epoll.add(STDIN_FILENO)) {
        throw std::runtime_error("准备监听失败。");
    }
}

int Server::run() {
    std::array<struct epoll_event, 8> events{};
    std::cout << "正在等待设备连接，端口 " << m_config.port() << '\n';
    std::cout.flush();
    while (true) {
        const int readyCount = m_epoll.wait(events.data(), static_cast<int>(events.size()));
        int eventIndex = 0;
        if (readyCount < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
        for (eventIndex = 0; eventIndex < readyCount; ++eventIndex) {
            const int readyDescriptor = events[static_cast<std::size_t>(eventIndex)].data.fd;
            if (readyDescriptor == m_listener.fileDescriptor()) {
                acceptDevice();
            } else if (m_readingStdin && readyDescriptor == STDIN_FILENO) {
                readStdin();
            } else if (m_device && m_device->connected() &&
                       readyDescriptor == m_device->fileDescriptor()) {
                m_device->onReadable();
            }
        }
        dropIfClosed();
    }
    if (m_device && m_device->connected()) {
        m_device->close(true);
    }
    return 0;
}

void Server::acceptDevice() {
    FileDescriptor client = m_listener.acceptClient();
    std::optional<DeviceSession> session;
    if (!client.valid()) {
        return;
    }
    /* shortcut: 同时只留一台设备，后连上的直接关掉。多台设备不在协作块 3。 */
    if (m_device && m_device->connected()) {
        return;
    }
    dropIfClosed();
    session = DeviceSession::open(m_epoll, std::move(client));
    if (!session.has_value()) {
        return;
    }
    m_device = std::move(*session);
    say("设备已连接");
}

void Server::readStdin() {
    char readChunk[4096];
    const ssize_t byteCount = ::read(STDIN_FILENO, readChunk, sizeof readChunk);
    int appendResult = 0;
    if (byteCount < 0) {
        if (errno == EINTR) {
            return;
        }
        m_epoll.remove(STDIN_FILENO);
        m_readingStdin = false;
        return;
    }
    if (byteCount == 0) {
        m_epoll.remove(STDIN_FILENO);
        m_readingStdin = false;
        return;
    }
    appendResult = m_stdinLines.append(readChunk, static_cast<std::size_t>(byteCount));
    while (true) {
        std::string line;
        if (!m_stdinLines.pop(line)) {
            break;
        }
        dispatchLine(line);
    }
    if (appendResult != 0) {
        say("发送失败：这一行太长");
    }
}

void Server::dispatchLine(const std::string& line) {
    if (m_device && m_device->connected()) {
        m_device->sendUserLine(line);
        return;
    }
    if (line.empty()) {
        return;
    }
    say("发送失败：没有连接");
}

void Server::dropIfClosed() {
    if (m_device && !m_device->connected()) {
        m_device.reset();
    }
}

}  // namespace signcast
