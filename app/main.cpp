#include "app.h"

#include <cstdlib>
#include <ctime>
#include <iostream>

int main(int, char*[]) {
    std::srand(static_cast<unsigned>(std::time(nullptr)));

    DemoApp app;
    try {
        return run(app);
    } catch (const std::exception& e) {
        std::cerr << "fatal: " << e.what() << std::endl;
        return 1;
    }
}
