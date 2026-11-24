#ifndef NETWORK_H
#define NETWORK_H

#include <netinet/in.h>

typedef struct {
    int socket_fd;
    struct sockaddr_in broadcast_address;
} UdpSocket;

int udp_socket_open(UdpSocket* udp_socket);

#endif
