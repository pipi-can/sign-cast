#include "DeviceSession.h"

#include "net/Epoll.h"
#include "util/Console.h"
#include "json_line.h"

#include <cerrno>
#include <cstdlib>
#include <iostream>
#include <utility>

namespace signcast {

std::optional<DeviceSession> DeviceSession::open(Epoll& epoll, FileDescriptor socket) {
    JsonExchange* messageExchange = nullptr;
    if (!socket.valid()) {
        return std::nullopt;
    }
    if (!epoll.add(socket.descriptor())) {
        return std::nullopt;
    }
    messageExchange = json_exchange_new();
    if (messageExchange == nullptr) {
        epoll.remove(socket.descriptor());
        return std::nullopt;
    }
    return DeviceSession(epoll, std::move(socket), messageExchange);
}

DeviceSession::DeviceSession(Epoll& epoll, FileDescriptor socket, JsonExchange* messageExchange)
    : m_epoll(&epoll), m_fileDescriptor(std::move(socket)), m_messageExchange(messageExchange) {}

DeviceSession::~DeviceSession() {
    if (m_fileDescriptor.valid() && m_epoll != nullptr) {
        m_epoll->remove(m_fileDescriptor.descriptor());
    }
    json_exchange_free(m_messageExchange);
    m_messageExchange = nullptr;
}

DeviceSession::DeviceSession(DeviceSession&& other) noexcept
    : m_epoll(other.m_epoll),
      m_fileDescriptor(std::move(other.m_fileDescriptor)),
      m_messageExchange(other.m_messageExchange) {
    other.m_epoll = nullptr;
    other.m_messageExchange = nullptr;
}

DeviceSession& DeviceSession::operator=(DeviceSession&& other) noexcept {
    if (this != &other) {
        if (m_fileDescriptor.valid() && m_epoll != nullptr) {
            m_epoll->remove(m_fileDescriptor.descriptor());
        }
        json_exchange_free(m_messageExchange);
        m_epoll = other.m_epoll;
        m_fileDescriptor = std::move(other.m_fileDescriptor);
        m_messageExchange = other.m_messageExchange;
        other.m_epoll = nullptr;
        other.m_messageExchange = nullptr;
    }
    return *this;
}

void DeviceSession::close(bool announceSendFail) {
    bool wasWaiting = false;
    if (!m_fileDescriptor.valid()) {
        return;
    }
    wasWaiting = m_messageExchange != nullptr && json_exchange_peer_gone(m_messageExchange) == 1;
    if (m_epoll != nullptr) {
        m_epoll->remove(m_fileDescriptor.descriptor());
    }
    m_fileDescriptor.reset();
    if (announceSendFail && wasWaiting) {
        say("发送失败：没有连接");
    }
    say("设备已断开");
}

void DeviceSession::sendUserLine(const std::string& line) {
    const char* errorText = nullptr;
    const int checkResult =
        json_exchange_check_send(m_messageExchange, m_fileDescriptor.valid() ? 1 : 0, line.c_str(),
                                 &errorText);
    if (checkResult == 1) {
        return;
    }
    if (checkResult < 0) {
        std::cout << "发送失败：" << (errorText != nullptr ? errorText : "没有发出去") << '\n';
        std::cout.flush();
        return;
    }
    if (json_line_write_all(m_fileDescriptor.descriptor(), line.data(), line.size()) != 0 ||
        json_line_write_all(m_fileDescriptor.descriptor(), "\n", 1) != 0) {
        say("发送失败：没有连接");
        close(false);
        return;
    }
    json_exchange_mark_waiting(m_messageExchange);
}

void DeviceSession::onReadable() {
    char readChunk[4096];
    const char* errorText = nullptr;
    const ssize_t byteCount = ::read(m_fileDescriptor.descriptor(), readChunk, sizeof readChunk);
    int feedResult = 0;
    if (byteCount < 0) {
        if (errno == EINTR) {
            return;
        }
        close(true);
        return;
    }
    if (byteCount == 0) {
        close(true);
        return;
    }
    feedResult = json_exchange_feed(m_messageExchange, readChunk, static_cast<std::size_t>(byteCount),
                                    &errorText);
    while (m_fileDescriptor.valid()) {
        JsonExEvent messageEvent;
        char* replyText = nullptr;
        int actionResult = 0;
        if (json_exchange_pop(m_messageExchange, &messageEvent) != 1) {
            break;
        }
        actionResult = json_exchange_act(m_fileDescriptor.descriptor(), &messageEvent, &replyText);
        if (replyText != nullptr) {
            say(replyText);
            std::free(replyText);
        }
        if (actionResult != 0) {
            close(true);
            break;
        }
    }
    if (feedResult != 0 && m_fileDescriptor.valid()) {
        if (json_exchange_waiting(m_messageExchange) == 1) {
            std::cout << "发送失败：" << (errorText != nullptr ? errorText : "收到超长行，连接已断开")
                      << '\n';
            std::cout.flush();
        } else if (errorText != nullptr) {
            say(errorText);
        }
        close(false);
    }
}

}  // namespace signcast
