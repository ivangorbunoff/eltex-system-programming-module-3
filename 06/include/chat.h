#ifndef CHAT_H
#define CHAT_H

#include <stdint.h>

#define CLIENT_ID_SIZE 32
#define PARTICIPANT_NAME_SIZE 32
#define MESSAGE_TEXT_SIZE 256

typedef enum {
    MESSAGE_JOIN = 1,
    MESSAGE_TEXT,
    MESSAGE_LEAVE
} MessageType;

typedef struct {
    uint8_t type;
    char client_id[CLIENT_ID_SIZE];
    char sender_name[PARTICIPANT_NAME_SIZE];
    char text[MESSAGE_TEXT_SIZE];
} ChatMessage;

int chat_run(const char* participant_name);

#endif
