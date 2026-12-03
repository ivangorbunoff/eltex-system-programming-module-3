#include <arpa/inet.h>
#include <stdio.h>

#include "ui.h"


static void print_mac_address(const uint8_t* address) {
    for (size_t index = 0; index < MAC_ADDRESS_SIZE; index++) {
        if (index > 0) {
            putchar(':');
        }

        printf("%02x", (unsigned) address[index]);
    }
}

void ui_show_usage(const char* program_name) {
    fprintf(
        stderr,
        "Использование: sudo %s -i <интерфейс> -f <chat|dns> [-p <UDP-порт>]\n",
        program_name
    );
}

void ui_show_error(const char* message) {
    fprintf(stderr, "%s\n", message);
}

void ui_show_system_error(const char* message) {
    perror(message);
}

void ui_show_capture_started(const char* interface_name, CaptureFilter filter, uint16_t filter_port) {
    const char* filter_name = filter == FILTER_CHAT ? "чат задания 6" : "DNS";

    printf("Интерфейс: %s\n", interface_name);
    printf("Фильтр: %s\n", filter_name);
    printf("UDP-порт: %u\n", (unsigned) filter_port);
    printf("Для завершения нажмите Ctrl+C\n");
}

void ui_show_segment(const CapturedSegment* segment) {
    char source_ip[INET_ADDRSTRLEN];
    char destination_ip[INET_ADDRSTRLEN];

    inet_ntop(AF_INET, &segment->source_ip, source_ip, sizeof(source_ip));
    inet_ntop(
        AF_INET,
        &segment->destination_ip,
        destination_ip,
        sizeof(destination_ip)
    );

    printf("\n[+%.6f с]\n", segment->elapsed_seconds);

    printf("MAC  ");
    print_mac_address(segment->source_mac);
    printf(" -> ");
    print_mac_address(segment->destination_mac);
    putchar('\n');

    printf("IPv4 %s -> %s\n", source_ip, destination_ip);
    printf(
        "UDP  %u -> %u\n",
        (unsigned) segment->source_port,
        (unsigned) segment->destination_port
    );
    printf("Данные UDP: %zu байт\n", segment->payload_size);
}
