#include "ui.h"

#include <stdio.h>

void ui_show_client_usage(const char* program_name) {
    fprintf(stderr, "Использование: %s <имя> [IPv4-адрес сервера]\n", program_name);
}

void ui_show_server_usage(const char* program_name) {
    fprintf(stderr, "Использование: %s\n", program_name);
}

void ui_show_error(const char* message) {
    fprintf(stderr, "%s\n", message);
}

void ui_show_system_error(const char* message) {
    perror(message);
}

void ui_show_server_started(int port) {
    printf("Сервер запущен на порту %d\n", port);
}

void ui_show_participant_joined(const char* participant_name) {
    printf("%s подключился\n", participant_name);
}

void ui_show_chat_message(const char* message) {
    printf("%s\n", message);
}

void ui_show_participant_left(const char* participant_name) {
    printf("%s отключился\n", participant_name);
}

void ui_show_server_disconnected(void) {
    printf("Соединение с сервером закрыто\n");
}

void ui_show_client_started(
    const char* participant_name,
    const char* server_address,
    int port
) {
    printf("Чат запущен. Ваше имя: %s\n", participant_name);
    printf("Сервер: %s:%d\n", server_address, port);
    printf("Введите сообщение или нажмите Ctrl+D для выхода\n");
}

void ui_show_file_sending(const char* file_name) {
    printf("Отправляется файл: %s\n", file_name);
}

void ui_show_file_sent(const char* file_name) {
    printf("Файл отправлен: %s\n", file_name);
}

void ui_show_file_receiving(const char* sender_name, const char* file_path) {
    printf("%s отправляет файл: %s\n", sender_name, file_path);
}

void ui_show_file_received(const char* file_path) {
    printf("Файл получен: %s\n", file_path);
}