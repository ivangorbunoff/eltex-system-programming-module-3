#include "server.h"
#include "ui.h"

#include <stdlib.h>

int main(int argc, char* argv[]) {
    if (argc != 1) {
        ui_show_server_usage(argv[0]);
        return EXIT_FAILURE;
    }

    return server_run();
}
