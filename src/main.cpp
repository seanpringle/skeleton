#include "gui_app.h"
#include "config.h"

#include <cstdlib>
#include <ctime>
#include <iostream>
#include <memory>

int main(int, char*[]) {
    Config cfg; // Default font settings only

    int exit_code = 0;
    try {
        exit_code = gui_main(cfg);
    } catch (const std::exception& e) {
        std::cerr << "fatal: " << e.what() << std::endl;
        exit_code = 1;
    }
    return exit_code;
}
