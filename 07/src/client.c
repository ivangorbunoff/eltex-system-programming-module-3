#include <arpa/inet.h>
#include <errno.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <stdint.h>
#include <fcntl.h>
#include <sys/stat.h>

#include "client.h"
#include "protocol.h"
#include "ui.h"

#define FILE_COMMAND_PREFIX "/file "
#define DOWNLOAD_DIRECTORY "downloads"

typedef struct {
    int file_fd;
    char file_name[FILE_NAME_SIZE];
} OutgoingFile;

typedef struct {
    uint32_t sender_id;
    int file_fd;
    char path[PATH_MAX];
} IncomingFile;

typedef struct {
    int socket_fd;
    FrameReader reader;
    OutgoingFile outgoing_file;
    IncomingFile* incoming_files;
    size_t incoming_file_count;
} Client;

static int connect_to_server(const char* server_address) {
    int socket_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (socket_fd == -1) {
        return -1;
    }

    struct sockaddr_in address = {
        .sin_family = AF_INET,
        .sin_port = htons(SERVER_PORT)
    };

    int conversion_result = inet_pton(
        AF_INET,
        server_address,
        &address.sin_addr
    );

    if (conversion_result != 1) {
        if (conversion_result == 0) {
            errno = EINVAL;
        }

        close(socket_fd);
        return -1;
    }

    if (connect(socket_fd, (struct sockaddr*) &address, sizeof(address)) == -1) {
        close(socket_fd);
        return -1;
    }

    return socket_fd;
}

static int start_outgoing_file(Client* client, const char* file_path) {
    if (client->outgoing_file.file_fd != -1) {
        ui_show_error("Сейчас отправляется другой файл");
        return 0;
    }

    const char* file_name = strrchr(file_path, '/');

    if (file_name == NULL) {
        file_name = file_path;
    } else {
        file_name++;
    }

    if (file_name[0] == '\0') {
        ui_show_error("Не указано имя файла");
        return 0;
    }

    if (strlen(file_name) >= FILE_NAME_SIZE) {
        ui_show_error("Слишком длинное имя файла");
        return 0;
    }

    int file_fd = open(file_path, O_RDONLY);

    if (file_fd == -1) {
        ui_show_system_error("Не удалось открыть файл");
        return 0;
    }

    FileBeginPayload file_info = {0};

    memcpy(file_info.file_name, file_name, strlen(file_name) + 1);

    if (frame_send(client->socket_fd, FRAME_FILE_BEGIN, &file_info, sizeof(file_info)) == -1) {
        ui_show_system_error("Не удалось начать отправку файла");
        close(file_fd);
        return -1;
    }

    client->outgoing_file.file_fd = file_fd;

    memcpy(client->outgoing_file.file_name, file_name, strlen(file_name) + 1);
    ui_show_file_sending(file_name);

    return 0;
}

static int send_next_file_chunk(Client* client) {
    FileChunkPayload chunk = {0};

    ssize_t bytes_read;

    do {
        bytes_read = read(
            client->outgoing_file.file_fd,
            chunk.data,
            sizeof(chunk.data)
        );
    } while (bytes_read == -1 && errno == EINTR);

    if (bytes_read == -1) {
        ui_show_system_error("Не удалось прочитать отправляемый файл");
        close(client->outgoing_file.file_fd);
        client->outgoing_file.file_fd = -1;
        return -1;
    }

    int is_end_of_file = bytes_read == 0;

    if (!is_end_of_file) {
        size_t payload_size = sizeof(chunk.sender_id) + (size_t) bytes_read;

        if (
            frame_send(
                client->socket_fd,
                FRAME_FILE_CHUNK,
                &chunk,
                payload_size
            ) == -1
        ) {
            ui_show_system_error("Не удалось отправить блок файла");
            close(client->outgoing_file.file_fd);
            client->outgoing_file.file_fd = -1;
            return -1;
        }

        return 0;
    }

    uint32_t sender_id = 0;

    int send_result = frame_send(
        client->socket_fd,
        FRAME_FILE_END,
        &sender_id,
        sizeof(sender_id)
    );

    close(client->outgoing_file.file_fd);
    client->outgoing_file.file_fd = -1;

    if (send_result == -1) {
        ui_show_system_error("Не удалось завершить отправку файла");
        return -1;
    }

    ui_show_file_sent(client->outgoing_file.file_name);

    return 0;
}

static int start_incoming_file(Client* client, FileBeginPayload* file_info) {
    IncomingFile incoming_file = {
        .sender_id = ntohl(file_info->sender_id),
        .file_fd = -1
    };

    if (mkdir(DOWNLOAD_DIRECTORY, 0755) == -1 && errno != EEXIST) {
        ui_show_system_error("Не удалось создать каталог downloads");
        return -1;
    }

    snprintf(
        incoming_file.path,
        sizeof(incoming_file.path),
        "%s/%u_%s",
        DOWNLOAD_DIRECTORY,
        (unsigned) incoming_file.sender_id,
        file_info->file_name
    );

    incoming_file.file_fd = open(incoming_file.path, O_WRONLY | O_CREAT | O_TRUNC, 0644);

    if (incoming_file.file_fd == -1) {
        ui_show_system_error("Не удалось создать получаемый файл");
        return -1;
    }

    IncomingFile* resized_array_files = realloc(
        client->incoming_files,
        (client->incoming_file_count + 1) * sizeof(IncomingFile)
    );

    if (resized_array_files == NULL) {
        ui_show_system_error("Не удалось сохранить информацию о файле");
        close(incoming_file.file_fd);
        return -1;
    }

    client->incoming_files = resized_array_files;
    client->incoming_files[client->incoming_file_count] = incoming_file;
    client->incoming_file_count++;

    ui_show_file_receiving(file_info->sender_name, incoming_file.path);

    return 0;
}

static size_t find_incoming_file_index(const Client* client, uint32_t sender_id) {
    for (size_t index = 0; index < client->incoming_file_count; index++) {
        if (client->incoming_files[index].sender_id == sender_id) {
            return index;
        }
    }

    return client->incoming_file_count;
}

static int write_file_data(int file_fd, const void* data, size_t data_size) {
    const unsigned char* bytes = data;
    size_t total_written = 0;

    while (total_written < data_size) {
        ssize_t written = write(
            file_fd,
            bytes + total_written,
            data_size - total_written
        );

        if (written == -1) {
            if (errno == EINTR) {
                continue;
            }

            return -1;
        }

        if (written == 0) {
            errno = EIO;
            return -1;
        }

        total_written += (size_t) written;
    }

    return 0;
}

static int handle_server_event(Client* client) {
    FrameReceiveResult result = frame_receive_step(
        client->socket_fd,
        &client->reader
    );

    if (result == FRAME_RECEIVE_INCOMPLETE) {
        return 0;
    }

    if (result == FRAME_RECEIVE_CLOSED) {
        ui_show_server_disconnected();
        return -1;
    }

    if (result == FRAME_RECEIVE_ERROR) {
        ui_show_system_error("Ошибка получения данных от сервера");
        return -1;
    }

    size_t payload_size = client->reader.header.payload_size;
    uint32_t frame_type = client->reader.header.type;

    if (frame_type == FRAME_FILE_BEGIN) {
        if (payload_size != sizeof(FileBeginPayload)) {
            ui_show_error("Сервер прислал некорректное начало файла");
            return -1;
        }

        FileBeginPayload* file_info = (FileBeginPayload*) client->reader.payload;

        if (start_incoming_file(client, file_info) == -1) {
            return -1;
        }

        frame_reader_reset(&client->reader);
        return 0;
    }

    if (frame_type == FRAME_FILE_CHUNK) {
        size_t minimum_payload_size = sizeof(uint32_t) + 1;

        if (payload_size < minimum_payload_size) {
            ui_show_error("Сервер прислал некорректный блок файла");
            return -1;
        }

        FileChunkPayload* chunk = (FileChunkPayload*) client->reader.payload;
        uint32_t sender_id = ntohl(chunk->sender_id);
        size_t file_index = find_incoming_file_index(client, sender_id);

        if (file_index == client->incoming_file_count) {
            ui_show_error("Не найден файл для полученного блока");
            return -1;
        }

        size_t data_size = payload_size - sizeof(chunk->sender_id);
        int file_fd = client->incoming_files[file_index].file_fd;

        if (write_file_data(file_fd, chunk->data, data_size) == -1) {
            ui_show_system_error("Не удалось записать блок файла");
            return -1;
        }

        frame_reader_reset(&client->reader);
        return 0;
    }

    if (frame_type == FRAME_FILE_END) {
        if (payload_size != sizeof(uint32_t)) {
            ui_show_error("Сервер прислал некорректное завершение файла");
            return -1;
        }

        uint32_t network_sender_id;

        memcpy(
            &network_sender_id,
            client->reader.payload,
            sizeof(network_sender_id)
        );

        uint32_t sender_id = ntohl(network_sender_id);
        size_t file_index = find_incoming_file_index(client, sender_id);

        if (file_index == client->incoming_file_count) {
            ui_show_error("Не найден завершённый файл");
            return -1;
        }

        IncomingFile* incoming_file = &client->incoming_files[file_index];

        close(incoming_file->file_fd);
        ui_show_file_received(incoming_file->path);

        client->incoming_file_count--;
        client->incoming_files[file_index] = client->incoming_files[client->incoming_file_count];

        frame_reader_reset(&client->reader);
        return 0;
    }

    if (payload_size == 0 || client->reader.payload[payload_size - 1] != '\0') {
        ui_show_error("Сервер прислал некорректную строку");
        return -1;
    }

    const char* message = (char*) client->reader.payload;

    if (frame_type == FRAME_JOIN) {
        ui_show_participant_joined(message);
    } else if (frame_type == FRAME_TEXT) {
        ui_show_chat_message(message);
    } else if (frame_type == FRAME_LEAVE) {
        ui_show_participant_left(message);
    } else {
        ui_show_error("Сервер прислал неизвестный тип записи");
        return -1;
    }

    frame_reader_reset(&client->reader);

    return 0;
}

static int client_loop(Client* client) {
    char text[MESSAGE_TEXT_BUFFER_SIZE];

    while (1) {
        fd_set read_fds;
        fd_set write_fds;

        FD_ZERO(&read_fds);
        FD_ZERO(&write_fds);
        FD_SET(STDIN_FILENO, &read_fds);
        FD_SET(client->socket_fd, &read_fds);

        if (client->outgoing_file.file_fd != -1) {
            FD_SET(client->socket_fd, &write_fds);
        }

        int ready_count = select(client->socket_fd + 1, &read_fds, &write_fds, NULL, NULL);

        if (ready_count == -1) {
            if (errno == EINTR) {
                continue;
            }

            ui_show_system_error("Ошибка select");
            return -1;
        }

        if (FD_ISSET(client->socket_fd, &read_fds)) {
            if (handle_server_event(client) == -1) {
                return -1;
            }
        }

        if (FD_ISSET(STDIN_FILENO, &read_fds)) {
            if (fgets(text, sizeof(text), stdin) == NULL) {
                if (ferror(stdin)) {
                    ui_show_system_error("Ошибка чтения stdin");
                    return -1;
                }

                frame_send(client->socket_fd, FRAME_LEAVE, NULL, 0);
                return 0;
            }

            text[strcspn(text, "\n")] = '\0';

            if (text[0] == '\0') {
                continue;
            }

            size_t command_length = strlen(FILE_COMMAND_PREFIX);

            if (strncmp(text, FILE_COMMAND_PREFIX, command_length) == 0) {
                if (start_outgoing_file(client, text + command_length) == -1) {
                    return -1;
                }

                continue;
            }

            if (frame_send(client->socket_fd, FRAME_TEXT, text, strlen(text) + 1) == -1) {
                ui_show_system_error("Ошибка отправки сообщения");
                return -1;
            }
        }

        if (
            client->outgoing_file.file_fd != -1 &&
            FD_ISSET(client->socket_fd, &write_fds)
        ) {
            if (send_next_file_chunk(client) == -1) {
                return -1;
            }
        }
    }
}

int client_run(const char* participant_name, const char* server_address) {
    Client client = {
        .socket_fd = connect_to_server(server_address),
        .outgoing_file.file_fd = -1
    };

    if (client.socket_fd == -1) {
        ui_show_system_error("Не удалось подключиться к серверу");
        return EXIT_FAILURE;
    }

    if (
        frame_send(
            client.socket_fd,
            FRAME_JOIN,
            participant_name,
            strlen(participant_name) + 1
        ) == -1
    ) {
        ui_show_system_error("Не удалось отправить имя участника");
        close(client.socket_fd);
        return EXIT_FAILURE;
    }

    ui_show_client_started(participant_name, server_address, SERVER_PORT);

    int loop_result = client_loop(&client);

    if (client.outgoing_file.file_fd != -1) {
        close(client.outgoing_file.file_fd);
    }

    for (size_t index = 0; index < client.incoming_file_count; index++) {
        close(client.incoming_files[index].file_fd);
    }

    free(client.incoming_files);
    close(client.socket_fd);

    if (loop_result == -1) {
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}