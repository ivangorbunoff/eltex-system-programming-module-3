#include <string.h>

#include "chat.h"
#include "ui.h"

int main(int argc, char* argv[]) {
    if (argc != 2) {
        ui_show_usage(argv[0]);
        return 1;
    }

    size_t participant_name_length = strlen(argv[1]);

    if (participant_name_length == 0 || participant_name_length >= PARTICIPANT_NAME_SIZE) {
        ui_show_error("Имя участника должно содержать от 1 до 31 байта");
        return 1;
    }

    return chat_run(argv[1]);
}
