#include "protocol.h"

#include <arpa/inet.h>
#include <errno.h>
#include <string.h>
#include <sys/socket.h>

static int send_all(int socket_fd, const void* data, size_t data_size) {
    const unsigned char* bytes = data;
    size_t sent_bytes = 0;

    while (sent_bytes < data_size) {
        ssize_t result = send(
            socket_fd,
            bytes + sent_bytes,
            data_size - sent_bytes,
            MSG_NOSIGNAL
        );

        if (result == -1) {
            if (errno == EINTR) {
                continue;
            }

            return -1;
        }

        if (result == 0) {
            errno = EIO;
            return -1;
        }

        sent_bytes += (size_t) result;
    }

    return 0;
}

static FrameReceiveResult receive_remaining_bytes(
    int socket_fd,
    void* buffer,
    size_t total_size,
    size_t* received_bytes
) {
    ssize_t result;

    do {
        result = recv(
            socket_fd,
            (unsigned char*) buffer + *received_bytes,
            total_size - *received_bytes,
            0
        );
    } while (result == -1 && errno == EINTR);

    if (result == -1) {
        return FRAME_RECEIVE_ERROR;
    }

    if (result == 0) {
        return FRAME_RECEIVE_CLOSED;
    }

    *received_bytes += (size_t) result;

    if (*received_bytes == total_size) {
        return FRAME_RECEIVE_COMPLETE;
    }

    return FRAME_RECEIVE_INCOMPLETE;
}

void frame_reader_reset(FrameReader* reader) {
    memset(reader, 0, sizeof(*reader));
}

int frame_send(
    int socket_fd,
    FrameType type,
    const void* payload,
    size_t payload_size
) {
    if (payload_size > MAX_FRAME_BUFFER_SIZE) {
        errno = EMSGSIZE;
        return -1;
    }

    if (payload_size > 0 && payload == NULL) {
        errno = EINVAL;
        return -1;
    }

    FrameHeader header = {
        .type = htonl((uint32_t) type),
        .payload_size = htonl((uint32_t) payload_size)
    };

    if (send_all(socket_fd, &header, sizeof(header)) == -1) {
        return -1;
    }

    if (payload_size == 0) {
        return 0;
    }

    return send_all(socket_fd, payload, payload_size);
}

FrameReceiveResult frame_receive_step(int socket_fd, FrameReader* reader) {
    if (reader->header_received < sizeof(reader->header)) {
        FrameReceiveResult result = receive_remaining_bytes(
            socket_fd,
            &reader->header,
            sizeof(reader->header),
            &reader->header_received
        );

        if (result != FRAME_RECEIVE_COMPLETE) {
            return result;
        }

        reader->header.type = ntohl(reader->header.type);
        reader->header.payload_size = ntohl(reader->header.payload_size);

        if (reader->header.payload_size > MAX_FRAME_BUFFER_SIZE) {
            errno = EMSGSIZE;
            return FRAME_RECEIVE_ERROR;
        }
    }

    if (reader->header.payload_size == 0) {
        return FRAME_RECEIVE_COMPLETE;
    }

    return receive_remaining_bytes(
        socket_fd,
        reader->payload,
        reader->header.payload_size,
        &reader->payload_received
    );
}
