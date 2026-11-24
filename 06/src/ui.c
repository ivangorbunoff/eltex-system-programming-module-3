#include <stdio.h>

#include "ui.h"

void ui_show_usage(const char* program_name) {
    fprintf(stderr, "Использование: %s <имя>\n", program_name);
}

void ui_show_error(const char* message) {
    fprintf(stderr, "Ошибка: %s\n", message);
}

void ui_show_system_error(const char* message) {
    perror(message);
}

void ui_show_chat_started(const char* participant_name) {
    printf("Чат запущен. Ваше имя: %s\n", participant_name);
    printf("Введите сообщение и нажмите Enter. Для выхода используйте Ctrl+C или Ctrl+D.\n");
}

void ui_show_participant_joined(const char* participant_name) {
    printf("%s подключился\n", participant_name);
}

void ui_show_message(const char* participant_name, const char* text) {
    printf("%s: %s\n", participant_name, text);
}

void ui_show_participant_left(const char* participant_name) {
    printf("%s отключился\n", participant_name);
}
