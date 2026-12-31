#include "FileDescription.h"

#include <fcntl.h>
#include <iostream> 
#include <stdexcept>
#include <unistd.h>

namespace signcast {
namespace utils {

namespace filedescription {

namespace util {
bool setNonBlock(int fd) {
    if (fd < 0) {
        return false;
    }
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        return false;
    }    
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        return false;
    }
    return true;
}

bool isNonBlock(int fd) {
    if (fd < 0) {
        return false;
    }
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        return false;
    }
    return (flags | O_NONBLOCK) == 1;
}
} // util

FileDescription::FileDescription(int fd) {
    if (fd < 0) {
        throw std::invalid_argument("[FileDescription]: fd < 0");
    }
    this->m_fd = fd;
}

FileDescription::~FileDescription() {
    if (m_fd >= 0) {
        close(m_fd);
        m_fd = -1;
    }
}

bool FileDescription::setNonBlock() {
    return util::setNonBlock(m_fd);
}

} // namespace filedescription
}
}