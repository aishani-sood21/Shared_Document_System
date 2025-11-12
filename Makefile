CC = gcc
CFLAGS = -Wall -Wextra -pthread -I./include -g
LDFLAGS = -pthread -lm

SRC_DIR = src_c
BUILD_DIR = build
BIN_DIR = bin

# Source files
COMMON_SRC = $(SRC_DIR)/common.c $(SRC_DIR)/cJSON.c $(SRC_DIR)/logging.c $(SRC_DIR)/hashmap.c
NAMESERVER_SRC = $(SRC_DIR)/nameserver.c
STORAGESERVER_SRC = $(SRC_DIR)/storageserver.c
CLIENT_SRC = $(SRC_DIR)/client.c

# Object files
COMMON_OBJ = $(BUILD_DIR)/common.o $(BUILD_DIR)/cJSON.o $(BUILD_DIR)/logging.o $(BUILD_DIR)/hashmap.o
NAMESERVER_OBJ = $(BUILD_DIR)/nameserver.o
STORAGESERVER_OBJ = $(BUILD_DIR)/storageserver.o
CLIENT_OBJ = $(BUILD_DIR)/client.o

# Executables
NAMESERVER_BIN = $(BIN_DIR)/nameserver
STORAGESERVER_BIN = $(BIN_DIR)/storageserver
CLIENT_BIN = $(BIN_DIR)/client

all: directories $(NAMESERVER_BIN) $(STORAGESERVER_BIN) $(CLIENT_BIN)

directories:
	@mkdir -p $(BUILD_DIR) $(BIN_DIR)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(NAMESERVER_BIN): $(COMMON_OBJ) $(NAMESERVER_OBJ)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(STORAGESERVER_BIN): $(COMMON_OBJ) $(STORAGESERVER_OBJ)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(CLIENT_BIN): $(COMMON_OBJ) $(CLIENT_OBJ)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)

.PHONY: all clean directories
