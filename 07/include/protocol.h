#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

#define PARTICIPANT_NAME_SIZE 32
#define FILE_NAME_SIZE 256
#define MESSAGE_TEXT_BUFFER_SIZE 512
#define FILE_CHUNK_SIZE 4096

#define SERVER_PORT 51000
#define DEFAULT_SERVER_ADDRESS "127.0.0.1"

typedef enum {
    FRAME_JOIN = 1,
    FRAME_TEXT,
    FRAME_LEAVE,
    FRAME_FILE_BEGIN,
    FRAME_FILE_CHUNK,
    FRAME_FILE_END
} FrameType;

typedef enum {
    FRAME_RECEIVE_ERROR = -1,
    FRAME_RECEIVE_INCOMPLETE = 0,
    FRAME_RECEIVE_COMPLETE = 1,
    FRAME_RECEIVE_CLOSED = 2
} FrameReceiveResult;

typedef struct {
    uint32_t type;
    uint32_t payload_size;
} FrameHeader;

typedef struct {
    uint32_t sender_id;
    char sender_name[PARTICIPANT_NAME_SIZE];
    char file_name[FILE_NAME_SIZE];
} FileBeginPayload;

typedef struct {
    uint32_t sender_id;
    unsigned char data[FILE_CHUNK_SIZE];
} FileChunkPayload;

#define MAX_FRAME_BUFFER_SIZE (sizeof(FileChunkPayload))

typedef struct {
    FrameHeader header;
    size_t header_received;
    unsigned char payload[MAX_FRAME_BUFFER_SIZE];
    size_t payload_received;
} FrameReader;

void frame_reader_reset(FrameReader* reader);

int frame_send(
    int socket_fd,
    FrameType type,
    const void* payload,
    size_t payload_size
);

FrameReceiveResult frame_receive_step(int socket_fd, FrameReader* reader);

#endif
