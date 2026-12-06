/*
 * 往标准输出打一行并立刻刷出。测试和终端看的就是这些句子。
 */
#ifndef SIGNCAST_CONSOLE_H
#define SIGNCAST_CONSOLE_H

#include <iostream>
#include <string>

namespace signcast {

/*
 * @brief: 打印一行中文提示。
 * @param: text 不含换行的整句，来自调用方拼好的结果
 */
inline void say(const std::string& text) {
    std::cout << text << '\n';
    std::cout.flush();
}

}  // namespace signcast

#endif
