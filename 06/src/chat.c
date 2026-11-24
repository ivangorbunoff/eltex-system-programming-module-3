#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <pthread.h>

#include "chat.h"
#include "network.h"
#include "ui.h"

typedef struct {
    UdpSocket udp_socket;
    char client_id[CLIENT_ID_SIZE];
    const char* participant_name;
} ChatContext;

static volatile sig_atomic_t stop_requested = 0;

static void handle_sigint(int signal_number) {
    (void) signal_number;
    stop_requested = 1;
}

static void create_client_id(char* client_id, size_t client_id_size) {
    srand((unsigned) time(NULL));

    snprintf(client_id, client_id_size, "%ld-%u", (long) getpid(), (unsigned int) rand());
}

static int send_chat_message(const ChatContext* context, uint8_t message_type, const char* text) {
    ChatMessage message = {0};

    message.type = message_type;

    snprintf(message.client_id, sizeof(message.client_id), "%s", context->client_id);
    snprintf(message.sender_name, sizeof(message.sender_name), "%s", context->participant_name);
    snprintf(message.text, sizeof(message.text), "%s", text);

    ssize_t sent_bytes = sendto(
        context->udp_socket.socket_fd,
        &message,
        sizeof(message),
        0,
        (const struct sockaddr*) &context->udp_socket.broadcast_address,
        sizeof(context->udp_socket.broadcast_address)
    );

    if (sent_bytes == -1) {
        return -1;
    }

    return 0;
}

static void* receive_messages(void* argument) {
    const ChatContext* context = (const ChatContext*) argument;

    while (1) {
        ChatMessage message = {0};

        ssize_t received_bytes = recvfrom(context->udp_socket.socket_fd, &message, sizeof(message), 0, NULL, NULL);

        if (received_bytes == -1) {
            ui_show_system_error("Не удалось получить сообщение");
            return NULL;
        }

        if ((size_t) received_bytes != sizeof(message)) {
            continue;
        }

        message.client_id[CLIENT_ID_SIZE - 1] = '\0';
        message.sender_name[PARTICIPANT_NAME_SIZE - 1] = '\0';
        message.text[MESSAGE_TEXT_SIZE - 1] = '\0';

        int is_own_message = strcmp(message.client_id, context->client_id) == 0;

        if (is_own_message) {
            continue;
        }

        switch (message.type) {
            case MESSAGE_JOIN:
                ui_show_participant_joined(message.sender_name);
                break;

            case MESSAGE_TEXT:
                ui_show_message(message.sender_name, message.text);
                break;

            case MESSAGE_LEAVE:
                ui_show_participant_left(message.sender_name);
                break;
        }
    }
}

static int stop_receiver_thread(pthread_t receiver_thread) {
    int thread_result = pthread_cancel(receiver_thread);

    if (thread_result != 0) {
        return thread_result;
    }

    return pthread_join(receiver_thread, NULL);
}

int chat_run(const char* participant_name) {

    ChatContext context = {0};

    context.participant_name = participant_name;
    create_client_id(context.client_id, sizeof(context.client_id));

    if (udp_socket_open(&context.udp_socket) == -1) {
        ui_show_system_error("Не удалось открыть UDP-сокет");
        return 1;
    }

    sigset_t sigint_set;

    sigemptyset(&sigint_set);
    sigaddset(&sigint_set, SIGINT);

    int thread_result = pthread_sigmask(SIG_BLOCK, &sigint_set, NULL);

    if (thread_result != 0) {
        errno = thread_result;
        ui_show_system_error("Не удалось заблокировать SIGINT");
        close(context.udp_socket.socket_fd);
        return 1;
    }

    struct sigaction sigint_action = {0};

    sigint_action.sa_handler = handle_sigint;
    sigemptyset(&sigint_action.sa_mask);

    if (sigaction(SIGINT, &sigint_action, NULL) == -1) {
        ui_show_system_error("Не удалось установить обработчик SIGINT");
        close(context.udp_socket.socket_fd);
        return 1;
    }

    pthread_t receiver_thread;

    thread_result = pthread_create(&receiver_thread, NULL, receive_messages, &context);

    if (thread_result != 0) {
        errno = thread_result;
        ui_show_system_error("Не удалось создать поток приёма");
        close(context.udp_socket.socket_fd);
        return 1;
    }

    thread_result = pthread_sigmask(SIG_UNBLOCK, &sigint_set, NULL);

    if (thread_result != 0) {
        errno = thread_result;
        ui_show_system_error("Не удалось разблокировать SIGINT");
        (void) stop_receiver_thread(receiver_thread);
        close(context.udp_socket.socket_fd);
        return 1;
    }

    if (send_chat_message(&context, MESSAGE_JOIN, "") == -1) {
        ui_show_system_error("Не удалось отправить сообщение о подключении");
        (void) stop_receiver_thread(receiver_thread);
        close(context.udp_socket.socket_fd);
        return 1;
    }

    ui_show_chat_started(participant_name);

    int exit_code = 0;
    char text[MESSAGE_TEXT_SIZE];

    while (!stop_requested) {
        if (fgets(text, sizeof(text), stdin) == NULL) {
            if (ferror(stdin) && !stop_requested) {
                ui_show_system_error("Не удалось прочитать сообщение");
                exit_code = 1;
            }

            break;
        }

        text[strcspn(text, "\n")] = '\0';

        if (text[0] == '\0') {
            continue;
        }

        if (send_chat_message(&context, MESSAGE_TEXT, text) == -1) {
            ui_show_system_error("Не удалось отправить сообщение");
            exit_code = 1;
            break;
        }

        ui_show_message(participant_name, text);
    }

    if (send_chat_message(&context, MESSAGE_LEAVE, "") == -1) {
        ui_show_system_error("Не удалось отправить сообщение об отключении");
        exit_code = 1;
    }

    thread_result = stop_receiver_thread(receiver_thread);

    if (thread_result != 0) {
        errno = thread_result;
        ui_show_system_error("Не удалось завершить поток приёма");
        exit_code = 1;
    }

    if (close(context.udp_socket.socket_fd) == -1) {
        ui_show_system_error("Не удалось закрыть UDP-сокет");
        exit_code = 1;
    }

    return exit_code;
}