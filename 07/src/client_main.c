#include "client.h"
#include "protocol.h"
#include "ui.h"

#include <stdlib.h>
#include <string.h>

int main(int argc, char* argv[]) {
    if (argc < 2 || argc > 3) {
        ui_show_client_usage(argv[0]);
        return EXIT_FAILURE;
    }

    size_t name_length = strlen(argv[1]);

    if (name_length == 0 || name_length >= PARTICIPANT_NAME_SIZE) {
        ui_show_error("Имя участника должно занимать от 1 до 31 байта");
        return EXIT_FAILURE;
    }

    const char* server_address = DEFAULT_SERVER_ADDRESS;

    if (argc == 3) {
        server_address = argv[2];
    }

    return client_run(argv[1], server_address);
}
