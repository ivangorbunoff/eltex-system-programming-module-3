#include <sys/socket.h>
#include <unistd.h>

#include "network.h"

#define CHAT_PORT 50000

int udp_socket_open(UdpSocket* udp_socket) {
    int enabled = 1;

    udp_socket->socket_fd = socket(AF_INET, SOCK_DGRAM, 0);

    if (udp_socket->socket_fd == -1) {
        return -1;
    }

    if (setsockopt(udp_socket->socket_fd, SOL_SOCKET, SO_BROADCAST, &enabled, sizeof(enabled)) == -1) {
        close(udp_socket->socket_fd);
        return -1;
    }

    struct sockaddr_in local_address = {0};

    local_address.sin_family = AF_INET;
    local_address.sin_port = htons(CHAT_PORT);
    local_address.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(udp_socket->socket_fd, (struct sockaddr*) &local_address, sizeof(local_address)) == -1) {
        close(udp_socket->socket_fd);
        return -1;
    }

    struct sockaddr_in broadcast_address = {0};

    broadcast_address.sin_family = AF_INET;
    broadcast_address.sin_port = htons(CHAT_PORT);
    broadcast_address.sin_addr.s_addr = htonl(INADDR_BROADCAST);

    udp_socket->broadcast_address = broadcast_address;

    return 0;
}
