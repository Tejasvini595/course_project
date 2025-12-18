# Docs++ Distributed File System Makefile

CC = gcc
CFLAGS = -Wall -Wextra -pthread -g
INCLUDES = -I./common

# Directories
COMMON_DIR = common
NM_DIR = name_server
SS_DIR = storage_server
CLIENT_DIR = client

# Common object files
COMMON_OBJS = $(COMMON_DIR)/protocol.o $(COMMON_DIR)/utils.o

# Targets
all: name_server storage_server client_app

# Name Server
name_server: $(NM_DIR)/nm_main.o $(NM_DIR)/name_server.o $(COMMON_OBJS)
	$(CC) $(CFLAGS) -o nm $^ -pthread

$(NM_DIR)/nm_main.o: $(NM_DIR)/nm_main.c $(NM_DIR)/name_server.h
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(NM_DIR)/name_server.o: $(NM_DIR)/name_server.c $(NM_DIR)/name_server.h
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

# Storage Server
storage_server: $(SS_DIR)/ss_main.o $(SS_DIR)/storage_server.o $(COMMON_OBJS)
	$(CC) $(CFLAGS) -o ss $^ -pthread

$(SS_DIR)/ss_main.o: $(SS_DIR)/ss_main.c $(SS_DIR)/storage_server.h
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(SS_DIR)/storage_server.o: $(SS_DIR)/storage_server.c $(SS_DIR)/storage_server.h
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

# Client
client_app: $(CLIENT_DIR)/client_main.o $(CLIENT_DIR)/client.o $(COMMON_OBJS)
	$(CC) $(CFLAGS) -o client_app $^ -pthread

$(CLIENT_DIR)/client_main.o: $(CLIENT_DIR)/client_main.c $(CLIENT_DIR)/client.h
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(CLIENT_DIR)/client.o: $(CLIENT_DIR)/client.c $(CLIENT_DIR)/client.h
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

# Common objects
$(COMMON_DIR)/protocol.o: $(COMMON_DIR)/protocol.c $(COMMON_DIR)/protocol.h
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

$(COMMON_DIR)/utils.o: $(COMMON_DIR)/utils.c $(COMMON_DIR)/utils.h
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

# Clean
clean:
	rm -f $(COMMON_DIR)/*.o $(NM_DIR)/*.o $(SS_DIR)/*.o $(CLIENT_DIR)/*.o
	rm -f nm ss client_app
	rm -f $(NM_DIR)/nm_logs.txt
	rm -rf storage_ss1 storage_ss2

# Setup directories
setup:
	mkdir -p $(NM_DIR) $(SS_DIR) $(CLIENT_DIR) $(COMMON_DIR)
	mkdir -p storage_ss1 storage_ss2

.PHONY: all clean setup
