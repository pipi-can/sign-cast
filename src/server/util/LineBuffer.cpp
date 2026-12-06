#include "LineBuffer.h"

#include "json_line.h"

#include <cstdlib>
#include <stdexcept>

namespace signcast {

LineBuffer::LineBuffer() : m_lineBuffer(json_line_buf_new()) {
    if (m_lineBuffer == nullptr) {
        throw std::runtime_error("准备监听失败。");
    }
}

LineBuffer::~LineBuffer() { json_line_buf_free(m_lineBuffer); }

int LineBuffer::append(const char* data, std::size_t size) {
    return json_line_buf_append(m_lineBuffer, data, size);
}

bool LineBuffer::pop(std::string& line) {
    char* lineText = nullptr;
    if (json_line_buf_pop(m_lineBuffer, &lineText) != 1) {
        return false;
    }
    line.assign(lineText == nullptr ? "" : lineText);
    std::free(lineText);
    return true;
}

}  // namespace signcast
