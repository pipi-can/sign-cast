#include "system/init.h"

int main(int argc, const char* argv[]) {
    signcast::system::Initializer::getInstance().init();

    return 0;
}
