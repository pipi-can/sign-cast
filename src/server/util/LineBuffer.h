/*
 * 把标准输入切成一行一行。超长规则在 src/protocol，这里只负责保管缓冲。
 * 只给服务端这一个线程用。
 */
#ifndef SIGNCAST_LINE_BUFFER_H
#define SIGNCAST_LINE_BUFFER_H

#include <cstddef>
#include <string>

struct JsonLineBuf;

namespace signcast {

class LineBuffer {
public:
    /*
     * @brief: 做一个空缓冲。内存不够时抛出 std::runtime_error。
     */
    LineBuffer();

    /*
     * @brief: 释放缓冲。
     */
    ~LineBuffer();

    LineBuffer(const LineBuffer&) = delete;
    LineBuffer& operator=(const LineBuffer&) = delete;

    /*
     * @brief: 把新读到的字节接进去。
     * @param: data 新字节，来自 read
     * @param: size 字节数
     * @retval: 0 接上了；-1 当前行超过 1 MiB，不完整的那截已丢掉
     */
    int append(const char* data, std::size_t size);

    /*
     * @brief: 取出已经到齐的一行。行尾换行不会留在结果里。
     * @param: line 成功时写入这一行。调用方提供字符串
     * @retval: true 取到了；false 还没有完整的一行
     */
    bool pop(std::string& line);

private:
    /* 协议层的行缓冲。构造时分配，析构时释放。 */
    JsonLineBuf* m_lineBuffer;
};

}  // namespace signcast

#endif
