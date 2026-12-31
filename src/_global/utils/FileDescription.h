#ifndef __FILE_DESCRIPTION_H__
#define __FILE_DESCRIPTION_H__

namespace signcast {
namespace utils {
namespace filedescription {

namespace util {
bool setNonBlock(int fd);

bool isNonBlock(int fd);
}

// 用于接管已经被open的fd，配合智能指针实现自动close
class FileDescription {
public: 
    FileDescription() = delete; // 必须传入fd
    FileDescription(int fd); 
    ~FileDescription();

    // 禁止拷贝
    FileDescription(const FileDescription&) = delete; 
    FileDescription& operator=(const FileDescription&) = delete;

    int getFd() const { return m_fd; } 

    bool setNonBlock(); 
private: 
    int m_fd; // 原始fd
};

}
}
}

#endif 