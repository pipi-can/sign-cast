/*
 * 能自动关掉的文件描述符。套接字和 epoll 都用它，避免忘记 close。
 * 对象不能复制。移交时用移动，原来的对象变成无效。
 */
#ifndef SIGNCAST_FILE_DESCRIPTOR_H
#define SIGNCAST_FILE_DESCRIPTOR_H

#include <unistd.h>

namespace signcast {

class FileDescriptor {
public:
    /*
     * @brief: 不持有任何描述符。
     */
    FileDescriptor() = default;

    /*
     * @brief: 接管一个已经打开的描述符。之后由析构函数关闭。
     * @param: fileDescriptor 操作系统返回的描述符。-1 表示无效
     */
    explicit FileDescriptor(int fileDescriptor) : m_fileDescriptor(fileDescriptor) {}

    /*
     * @brief: 如果还持有描述符，就关闭它。
     */
    ~FileDescriptor() { reset(); }

    FileDescriptor(const FileDescriptor&) = delete;
    FileDescriptor& operator=(const FileDescriptor&) = delete;

    /*
     * @brief: 把另一个对象的描述符拿过来。对方变成无效，不会关两次。
     * @param: other 被掏空的对象
     */
    FileDescriptor(FileDescriptor&& other) noexcept : m_fileDescriptor(other.m_fileDescriptor) {
        other.m_fileDescriptor = -1;
    }

    /*
     * @brief: 先关掉自己的，再拿走对方的描述符。
     * @param: other 被掏空的对象
     * @retval: 自己
     */
    FileDescriptor& operator=(FileDescriptor&& other) noexcept {
        if (this != &other) {
            reset();
            m_fileDescriptor = other.m_fileDescriptor;
            other.m_fileDescriptor = -1;
        }
        return *this;
    }

    /*
     * @brief: 取出描述符的数值，所有权仍在本对象。
     * @retval: 描述符；没有时是 -1
     */
    int descriptor() const { return m_fileDescriptor; }

    /*
     * @brief: 现在是否持有一个有效描述符。
     * @retval: true 有；false 没有
     */
    bool valid() const { return m_fileDescriptor >= 0; }

    /*
     * @brief: 关闭当前描述符。之后 valid 为 false。
     */
    void reset() {
        if (m_fileDescriptor >= 0) {
            ::close(m_fileDescriptor);
            m_fileDescriptor = -1;
        }
    }

private:
    /* 操作系统给的描述符数值。-1 表示当前没有。 */
    int m_fileDescriptor = -1;
};

}  // namespace signcast

#endif
