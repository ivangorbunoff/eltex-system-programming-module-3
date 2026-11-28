#include <arpa/inet.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdlib.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "protocol.h"
#include "server.h"
#include "ui.h"

#define EVENT_BATCH_SIZE 32

typedef struct {
    int socket_fd;
    uint32_t id;
    char name[PARTICIPANT_NAME_SIZE];
    FrameReader reader;
} ServerClient;

typedef struct {
    int listening_socket;
    int epoll_fd;
    ServerClient* clients;
    size_t client_count;
    uint32_t next_client_id;
} Server;

static int is_valid_string_frame(const FrameReader* reader, size_t maximum_size) {
    size_t payload_size = reader->header.payload_size;

    if (payload_size == 0 || payload_size > maximum_size) {
        return 0;
    }

    return reader->payload[payload_size - 1] == '\0';
}

static void broadcast_frame(
    Server* server,
    int excluded_socket,
    FrameType type,
    const void* payload,
    size_t payload_size
) {
    for (size_t index = 0; index < server->client_count; index++) {
        int socket_fd = server->clients[index].socket_fd;

        if (socket_fd != excluded_socket) {
            frame_send(socket_fd, type, payload, payload_size);
        }
    }
}

static int open_listening_socket(void) {
    int socket_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (socket_fd == -1) {
        return -1;
    }

    int reuse_address = 1;

    if (setsockopt(
        socket_fd,
        SOL_SOCKET,
        SO_REUSEADDR,
        &reuse_address,
        sizeof(reuse_address)
    ) == -1) {
        close(socket_fd);
        return -1;
    }

    struct sockaddr_in server_address = {
        .sin_family = AF_INET,
        .sin_port = htons(SERVER_PORT),
        .sin_addr.s_addr = htonl(INADDR_ANY)
    };

    if (bind(socket_fd, (struct sockaddr*) &server_address, sizeof(server_address)) == -1) {
        close(socket_fd);
        return -1;
    }

    if (listen(socket_fd, SOMAXCONN) == -1) {
        close(socket_fd);
        return -1;
    }

    return socket_fd;
}

static int epoll_add_socket(int epoll_fd, int socket_fd) {
    struct epoll_event event = {
        .events = EPOLLIN,
        .data.fd = socket_fd
    };

    return epoll_ctl(epoll_fd, EPOLL_CTL_ADD, socket_fd, &event);
}

static int accept_new_client(Server* server) {
    int client_socket = accept(server->listening_socket, NULL, NULL);

    if (client_socket == -1) {
        return -1;
    }

    ServerClient* resized_clients = realloc(
        server->clients,
        (server->client_count + 1) * sizeof(ServerClient)
    );

    if (resized_clients == NULL) {
        close(client_socket);
        return -1;
    }

    server->clients = resized_clients;

    ServerClient client = {
        .socket_fd = client_socket,
        .id = server->next_client_id
    };

    if (epoll_add_socket(server->epoll_fd, client_socket) == -1) {
        close(client_socket);
        return -1;
    }

    server->clients[server->client_count] = client;
    server->client_count++;
    server->next_client_id++;

    return 0;
}

static size_t find_client_index(const Server* server, int socket_fd) {
    for (size_t i = 0; i < server->client_count; i++) {
        if (server->clients[i].socket_fd == socket_fd) {
            return i;
        }
    }

    return server->client_count;
}

static void remove_client(Server* server, size_t client_index) {
    int socket_fd = server->clients[client_index].socket_fd;

    epoll_ctl(server->epoll_fd, EPOLL_CTL_DEL, socket_fd, NULL);
    close(socket_fd);

    server->clients[client_index] = server->clients[server->client_count - 1];
    server->client_count--;
}

static void disconnect_client(Server* server, size_t client_index) {
    ServerClient* client = &server->clients[client_index];

    if (client->name[0] != '\0') {
        broadcast_frame(
            server,
            client->socket_fd,
            FRAME_LEAVE,
            client->name,
            strlen(client->name) + 1
        );
    }

    remove_client(server, client_index);
}

static void handle_client_event(Server* server, size_t client_index) {
    ServerClient* client = &server->clients[client_index];

    FrameReceiveResult result = frame_receive_step(
        client->socket_fd,
        &client->reader
    );

    if (result == FRAME_RECEIVE_INCOMPLETE) {
        return;
    }

    if (result == FRAME_RECEIVE_ERROR || result == FRAME_RECEIVE_CLOSED) {
        disconnect_client(server, client_index);
        return;
    }

    uint32_t frame_type = client->reader.header.type;

    if (client->name[0] == '\0' && frame_type != FRAME_JOIN) {
        disconnect_client(server, client_index);
        return;
    }

    if (frame_type == FRAME_JOIN) {
        if (!is_valid_string_frame(&client->reader, PARTICIPANT_NAME_SIZE)) {
            disconnect_client(server, client_index);
            return;
        }

        memcpy(
            client->name,
            client->reader.payload,
            client->reader.header.payload_size
        );

        frame_reader_reset(&client->reader);

        broadcast_frame(
            server,
            client->socket_fd,
            FRAME_JOIN,
            client->name,
            strlen(client->name) + 1
        );

        return;
    }

    if (frame_type == FRAME_TEXT) {
        if (!is_valid_string_frame(&client->reader, MESSAGE_TEXT_BUFFER_SIZE)) {
            disconnect_client(server, client_index);
            return;
        }

        char message[
            PARTICIPANT_NAME_SIZE + MESSAGE_TEXT_BUFFER_SIZE + 1
        ];

        snprintf(
            message,
            sizeof(message),
            "%s: %.*s",
            client->name,
            MESSAGE_TEXT_BUFFER_SIZE - 1,
            (char*) client->reader.payload
        );

        frame_reader_reset(&client->reader);

        broadcast_frame(
            server,
            -1,
            FRAME_TEXT,
            message,
            strlen(message) + 1
        );

        return;
    }

    if (frame_type == FRAME_FILE_BEGIN) {
        if (client->reader.header.payload_size != sizeof(FileBeginPayload)) {
            disconnect_client(server, client_index);
            return;
        }

        FileBeginPayload* file_info = (FileBeginPayload*) client->reader.payload;

        if (memchr(file_info->file_name, '\0', FILE_NAME_SIZE) == NULL) {
            disconnect_client(server, client_index);
            return;
        }

        file_info->sender_id = htonl(client->id);

        memcpy(file_info->sender_name, client->name, sizeof(file_info->sender_name));

        broadcast_frame(
            server,
            client->socket_fd,
            FRAME_FILE_BEGIN,
            file_info,
            sizeof(*file_info)
        );

        frame_reader_reset(&client->reader);
        return;
    }

    if (frame_type == FRAME_FILE_CHUNK) {
        size_t payload_size = client->reader.header.payload_size;
        size_t min_payload_size = sizeof(uint32_t) + 1;

        if (payload_size < min_payload_size) {
            disconnect_client(server, client_index);
            return;
        }

        FileChunkPayload* chunk = (FileChunkPayload*) client->reader.payload;

        chunk->sender_id = htonl(client->id);

        broadcast_frame(
            server,
            client->socket_fd,
            FRAME_FILE_CHUNK,
            chunk,
            payload_size
        );

        frame_reader_reset(&client->reader);
        return;
    }

    if (frame_type == FRAME_FILE_END) {
        if (client->reader.header.payload_size != sizeof(uint32_t)) {
            disconnect_client(server, client_index);
            return;
        }

        uint32_t sender_id = htonl(client->id);

        frame_reader_reset(&client->reader);

        broadcast_frame(
            server,
            client->socket_fd,
            FRAME_FILE_END,
            &sender_id,
            sizeof(sender_id)
        );

        return;
    }

    if (frame_type == FRAME_LEAVE) {
        disconnect_client(server, client_index);
        return;
    }

    disconnect_client(server, client_index);
}

static int server_loop(Server* server) {
    struct epoll_event events[EVENT_BATCH_SIZE];

    while (1) {
        int ready_count = epoll_wait(server->epoll_fd, events, EVENT_BATCH_SIZE, -1);

        if (ready_count == -1) {
            if (errno == EINTR) {
                continue;
            }

            return -1;
        }

        for (int i = 0; i < ready_count; i++) {
            int socket_fd = events[i].data.fd;

            if (socket_fd == server->listening_socket) {
                if (accept_new_client(server) == -1) {
                    return -1;
                }

                continue;
            }

            size_t client_index = find_client_index(server, socket_fd);

            if (client_index == server->client_count) {
                continue;
            }

            handle_client_event(server, client_index);
        }
    }
}

int server_run(void) {
    Server server = {
        .listening_socket = -1,
        .epoll_fd = -1,
        .next_client_id = 1
    };

    server.listening_socket = open_listening_socket();

    if (server.listening_socket == -1) {
        ui_show_system_error("Не удалось создать серверный сокет");
        return EXIT_FAILURE;
    }

    server.epoll_fd = epoll_create1(0);

    if (server.epoll_fd == -1) {
        ui_show_system_error("Не удалось создать epoll");
        close(server.listening_socket);
        return EXIT_FAILURE;
    }

    if (epoll_add_socket(server.epoll_fd, server.listening_socket) == -1) {
        ui_show_system_error("Не удалось добавить серверный сокет в epoll");
        close(server.epoll_fd);
        close(server.listening_socket);
        return EXIT_FAILURE;
    }

    ui_show_server_started(SERVER_PORT);

    if (server_loop(&server) == -1) {
        ui_show_system_error("Ошибка сервера");
    }

    for (size_t index = 0; index < server.client_count; index++) {
        close(server.clients[index].socket_fd);
    }

    free(server.clients);
    close(server.epoll_fd);
    close(server.listening_socket);

    return EXIT_FAILURE;
}