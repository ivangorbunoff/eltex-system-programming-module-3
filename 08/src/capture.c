#include <arpa/inet.h>
#include <linux/if_ether.h>
#include <linux/if_packet.h>
#include <net/if.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <linux/ip.h>
#include <linux/udp.h>
#include <string.h>

#include "capture.h"
#include "ui.h"

#define FRAME_BUFFER_SIZE (ETH_HLEN + UINT16_MAX)
#define NANOSECONDS_PER_SECOND 1000000000.0
#define CHAT_MESSAGE_SIZE 321
#define CHAT_MIN_TYPE 1
#define CHAT_MAX_TYPE 3

int capture_run(const char* interface_name, CaptureFilter filter, uint16_t filter_port) {
    unsigned int interface_index = if_nametoindex(interface_name);

    if (interface_index == 0) {
        return -1;
    }

    int socket_fd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));

    if (socket_fd == -1) {
        return -1;
    }

    struct sockaddr_ll address = {
        .sll_family = AF_PACKET,
        .sll_protocol = htons(ETH_P_ALL),
        .sll_ifindex = (int) interface_index
    };

    if (bind(socket_fd, (struct sockaddr*) &address, sizeof(address)) == -1) {
        close(socket_fd);
        return -1;
    }

    struct timespec start_time;

    if (clock_gettime(CLOCK_MONOTONIC, &start_time) == -1) {
        close(socket_fd);
        return -1;
    }

    ui_show_capture_started(interface_name, filter, filter_port);

    unsigned char buffer[FRAME_BUFFER_SIZE];

    while (1) {
        ssize_t bytes = recvfrom(socket_fd, buffer, sizeof(buffer), 0, NULL, NULL);

        if (bytes == -1) {
            close(socket_fd);
            return -1;
        }

        size_t received_bytes = (size_t) bytes;
        size_t min_frame_bytes = sizeof(struct ethhdr) + sizeof(struct iphdr);

        if (received_bytes < min_frame_bytes) {
            continue;
        }

        struct ethhdr* ethernet_header = (struct ethhdr*) buffer;

        if (ntohs(ethernet_header->h_proto) != ETH_P_IP) {
            continue;
        }
        
        struct iphdr* ip_header = (struct iphdr*) (buffer + sizeof(struct ethhdr));

        if (ip_header->protocol != IPPROTO_UDP) {
            continue;
        }

        size_t ip_header_size = (size_t) ip_header->ihl * 4;

        if (ip_header_size < sizeof(struct iphdr)) {
            continue;
        }

        size_t udp_offset = sizeof(struct ethhdr) + ip_header_size;

        if (received_bytes < udp_offset + sizeof(struct udphdr)) {
            continue;
        }

        struct udphdr* udp_header = (struct udphdr*) (buffer + udp_offset);

        uint16_t source_port = ntohs(udp_header->source);
        uint16_t destination_port = ntohs(udp_header->dest);

        int matches_filter = source_port == filter_port || destination_port == filter_port;

        if (!matches_filter) {
            continue;
        }

        size_t udp_length = (size_t) ntohs(udp_header->len);

        if (udp_length < sizeof(struct udphdr)) {
            continue;
        }

        if (received_bytes < udp_offset + udp_length) {
            continue;
        }

        size_t payload_size = udp_length - sizeof(struct udphdr);
        unsigned char* payload = (unsigned char*) udp_header + sizeof(struct udphdr);
        int matches_chat_format = payload_size == CHAT_MESSAGE_SIZE &&
                                  payload[0] >= CHAT_MIN_TYPE && payload[0] <= CHAT_MAX_TYPE;

        if (filter == FILTER_CHAT && !matches_chat_format) {
            continue;
        }

        struct timespec current_time;

        if (clock_gettime(CLOCK_MONOTONIC, &current_time) == -1) {
            close(socket_fd);
            return -1;
        }

        CapturedSegment segment = {
            .source_ip = { .s_addr = ip_header->saddr },
            .destination_ip = { .s_addr = ip_header->daddr },
            .source_port = source_port,
            .destination_port = destination_port,
            .payload_size = payload_size
        };

        segment.elapsed_seconds =
            (double) (current_time.tv_sec - start_time.tv_sec) +
            (double) (current_time.tv_nsec - start_time.tv_nsec) / NANOSECONDS_PER_SECOND;

        memcpy(segment.source_mac, ethernet_header->h_source, MAC_ADDRESS_SIZE);
        memcpy(segment.destination_mac, ethernet_header->h_dest, MAC_ADDRESS_SIZE);

        ui_show_segment(&segment);
    }
}
