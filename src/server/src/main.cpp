#include "logger/Logger.h"

using namespace signcast;
int main(int argc, const char* argv[]) {
    
    

    static logger::Logger& log = logger::Logger::getInstance(logger::LogLevel::DEBUG,
                                     "/var/log/signcast/log", true);  

    return 0;
}
