#ifndef CAPTURE_H
#define CAPTURE_H

#include <netinet/in.h>
#include <stddef.h>
#include <stdint.h>

#define MAC_ADDRESS_SIZE 6

typedef enum {
    FILTER_CHAT,
    FILTER_DNS
} CaptureFilter;

typedef struct {
    double elapsed_seconds;
    uint8_t source_mac[MAC_ADDRESS_SIZE];
    uint8_t destination_mac[MAC_ADDRESS_SIZE];
    struct in_addr source_ip;
    struct in_addr destination_ip;
    uint16_t source_port;
    uint16_t destination_port;
    size_t payload_size;
} CapturedSegment;

int capture_run(const char* interface_name, CaptureFilter filter, uint16_t filter_port);

#endif
