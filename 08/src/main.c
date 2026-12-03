#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "capture.h"
#include "ui.h"

int main(int argc, char* argv[]) {
    const char* interface_name = NULL;
    const char* filter_name = NULL;
    const char* port_text = NULL;

    int option;

    while ((option = getopt(argc, argv, "i:f:p:")) != -1) {
        switch (option) {
            case 'i':
                interface_name = optarg;
                break;

            case 'f':
                filter_name = optarg;
                break;

            case 'p':
                port_text = optarg;
                break;

            default:
                ui_show_usage(argv[0]);
                return EXIT_FAILURE;
        }
    }

    if (interface_name == NULL || filter_name == NULL || optind != argc) {
        ui_show_usage(argv[0]);
        return EXIT_FAILURE;
    }

    CaptureFilter filter;
    uint16_t filter_port;

    if (strcmp(filter_name, "chat") == 0) {
        filter = FILTER_CHAT;
        filter_port = 50000;
    } else if (strcmp(filter_name, "dns") == 0) {
        filter = FILTER_DNS;
        filter_port = 53;
    } else {
        ui_show_error("Фильтр должен быть chat или dns");
        return EXIT_FAILURE;
    }

    if (port_text != NULL) {
        char* remaining_text;
        unsigned long port = strtoul(port_text, &remaining_text, 10);

        if (port == 0 || port > UINT16_MAX || remaining_text[0] != '\0') {
            ui_show_error("UDP-порт должен быть числом от 1 до 65535");
            return EXIT_FAILURE;
        }

        filter_port = (uint16_t) port;
    }

    if (capture_run(interface_name, filter, filter_port) == -1) {
        ui_show_system_error("Не удалось выполнить захват");
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
