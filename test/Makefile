CC = gcc
CFLAGS = -Wall -Wextra -pthread -I./include
LDFLAGS = -pthread

# Directories
SRC_DIR = src
BUILD_DIR = build
BIN_DIR = bin

# Source files
COMMON_SRC = $(SRC_DIR)/common/common.c
NS_SRC = $(SRC_DIR)/name_server/name_server.c
SS_SRC = $(SRC_DIR)/storage_server/storage_server.c
CLIENT_SRC = $(SRC_DIR)/client/client.c

# Object files
COMMON_OBJ = $(BUILD_DIR)/common.o
NS_OBJ = $(BUILD_DIR)/name_server.o
SS_OBJ = $(BUILD_DIR)/storage_server.o
CLIENT_OBJ = $(BUILD_DIR)/client.o

# Executables
NS_BIN = $(BIN_DIR)/name_server
SS_BIN = $(BIN_DIR)/storage_server
CLIENT_BIN = $(BIN_DIR)/client

.PHONY: all clean dirs

all: dirs $(NS_BIN) $(SS_BIN) $(CLIENT_BIN)

dirs:
	@mkdir -p $(BUILD_DIR) $(BIN_DIR) logs data

$(BUILD_DIR)/common.o: $(COMMON_SRC)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/name_server.o: $(NS_SRC)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/storage_server.o: $(SS_SRC)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/client.o: $(CLIENT_SRC)
	$(CC) $(CFLAGS) -c $< -o $@

$(NS_BIN): $(NS_OBJ) $(COMMON_OBJ)
	$(CC) $(LDFLAGS) $^ -o $@
	@echo "Name Server built successfully!"

$(SS_BIN): $(SS_OBJ) $(COMMON_OBJ)
	$(CC) $(LDFLAGS) $^ -o $@
	@echo "Storage Server built successfully!"

$(CLIENT_BIN): $(CLIENT_OBJ) $(COMMON_OBJ)
	$(CC) $(LDFLAGS) $^ -o $@
	@echo "Client built successfully!"

clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)
	@echo "Clean complete!"

run-ns:
	./$(NS_BIN) 8080

run-ss:
	./$(SS_BIN) 127.0.0.1 8080 ./data/ss1

run-client:
	./$(CLIENT_BIN) 127.0.0.1 8080
