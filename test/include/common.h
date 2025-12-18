#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <time.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>

// Configuration
#define MAX_BUFFER_SIZE 8192
#define MAX_FILENAME_LEN 256
#define MAX_USERNAME_LEN 64
#define MAX_PATH_LEN 512
#define MAX_CLIENTS 100
#define MAX_STORAGE_SERVERS 50
#define MAX_FILES_PER_SS 1000
#define MAX_COMMAND_LEN 1024

// Default Ports
#define NM_PORT 8080
#define SS_BASE_PORT 9000
#define CLIENT_BASE_PORT 10000

// Error Codes
typedef enum {
    SUCCESS = 0,
    ERR_FILE_NOT_FOUND = 1,
    ERR_PERMISSION_DENIED = 2,
    ERR_FILE_ALREADY_EXISTS = 3,
    ERR_INVALID_OPERATION = 4,
    ERR_SERVER_ERROR = 5,
    ERR_NETWORK_ERROR = 6,
    ERR_SENTENCE_LOCKED = 7,
    ERR_SENTENCE_OUT_OF_RANGE = 8,
    ERR_WORD_OUT_OF_RANGE = 9,
    ERR_STORAGE_SERVER_DOWN = 10,
    ERR_INVALID_USERNAME = 11,
    ERR_NOT_OWNER = 12,
    ERR_INVALID_ARGUMENT = 13,
    ERR_UNKNOWN = 99
} ErrorCode;

// Operation Types
typedef enum {
    OP_REGISTER_SS,
    OP_REGISTER_CLIENT,
    OP_CREATE,
    OP_DELETE,
    OP_READ,
    OP_WRITE,
    OP_STREAM,
    OP_VIEW,
    OP_INFO,
    OP_LIST,
    OP_ADDACCESS,
    OP_REMACCESS,
    OP_EXEC,
    OP_UNDO,
    OP_GET_SS_INFO,
    OP_ACK,
    OP_RESPONSE,
    OP_ERROR,
    OP_STOP,
    OP_HEARTBEAT,
    OP_DISCONNECT
} OperationType;

// Access Rights
typedef enum {
    ACCESS_NONE = 0,
    ACCESS_READ = 1,
    ACCESS_WRITE = 2,
    ACCESS_READWRITE = 3
} AccessRight;

// Message Structure for communication
typedef struct {
    OperationType operation;
    ErrorCode error_code;
    char username[MAX_USERNAME_LEN];
    char filename[MAX_FILENAME_LEN];
    char data[MAX_BUFFER_SIZE];
    int data_length;
    int flags; // For additional flags like -a, -l, etc.
} Message;

// File Metadata
typedef struct {
    char filename[MAX_FILENAME_LEN];
    char owner[MAX_USERNAME_LEN];
    time_t created_time;
    time_t modified_time;
    time_t accessed_time;
    char last_accessed_by[MAX_USERNAME_LEN];
    size_t file_size;
    int word_count;
    int char_count;
} FileMetadata;

// Storage Server Info
typedef struct {
    int id;
    char ip[INET_ADDRSTRLEN];
    int nm_port;
    int client_port;
    int is_alive;
    time_t last_heartbeat;
    char files[MAX_FILES_PER_SS][MAX_FILENAME_LEN];
    int file_count;
} StorageServerInfo;

// Client Info
typedef struct {
    int id;
    char username[MAX_USERNAME_LEN];
    char ip[INET_ADDRSTRLEN];
    int port;
    int socket_fd;
    time_t connected_time;
} ClientInfo;

// Utility Functions
void log_message(const char* component, const char* level, const char* message);
void log_operation(const char* component, const char* username, const char* operation, 
                   const char* filename, const char* ip, int port, ErrorCode status);
char* get_timestamp();
int send_message(int socket_fd, Message* msg);
int receive_message(int socket_fd, Message* msg);
const char* error_to_string(ErrorCode error);

#endif // COMMON_H
