#include "FileDescription.h"

#include <iostream> 
#include <stdexcept>
#include <unistd.h>

namespace signcast {
namespace utils {
namespace filedescription {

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

} // namespace filedescription
}
}