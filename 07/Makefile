CC = gcc
CFLAGS = -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic -Iinclude

CLIENT_TARGET = tcp_client
SERVER_TARGET = tcp_server
BUILD_DIR = build

COMMON_OBJECTS = $(BUILD_DIR)/protocol.o \
	$(BUILD_DIR)/ui.o

CLIENT_OBJECTS = $(BUILD_DIR)/client_main.o \
	$(BUILD_DIR)/client.o \
	$(COMMON_OBJECTS)

SERVER_OBJECTS = $(BUILD_DIR)/server_main.o \
	$(BUILD_DIR)/server.o \
	$(COMMON_OBJECTS)

HEADERS = $(wildcard include/*.h)

.PHONY: all clean

all: $(CLIENT_TARGET) $(SERVER_TARGET)

$(CLIENT_TARGET): $(CLIENT_OBJECTS)
	$(CC) $(CFLAGS) $(CLIENT_OBJECTS) -o $(CLIENT_TARGET)

$(SERVER_TARGET): $(SERVER_OBJECTS)
	$(CC) $(CFLAGS) $(SERVER_OBJECTS) -o $(SERVER_TARGET)

$(BUILD_DIR)/%.o: src/%.c $(HEADERS) | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

clean:
	rm -rf $(BUILD_DIR) $(CLIENT_TARGET) $(SERVER_TARGET)
