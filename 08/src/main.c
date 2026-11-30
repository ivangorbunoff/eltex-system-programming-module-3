#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>

#include "capture.h"
#include "ui.h"

int main(int argc, char* argv[]) {
    const char* interface_name = NULL;
    const char* port_text = NULL;

    int option;

    while ((option = getopt(argc, argv, "i:p:")) != -1) {
        switch (option) {
            case 'i':
                interface_name = optarg;
                break;

            case 'p':
                port_text = optarg;
                break;

            default:
                ui_show_usage(argv[0]);
                return EXIT_FAILURE;
        }
    }

    if (interface_name == NULL || port_text == NULL || optind != argc) {
        ui_show_usage(argv[0]);
        return EXIT_FAILURE;
    }

    char* remaining_text;
    unsigned long port = strtoul(port_text, &remaining_text, 10);

    if (port == 0 || port > UINT16_MAX || remaining_text[0] != '\0') {
        ui_show_error("UDP-порт должен быть числом от 1 до 65535");
        return EXIT_FAILURE;
    }

    if (capture_run(interface_name, (uint16_t) port) == -1) {
        ui_show_system_error("Не удалось выполнить захват");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
