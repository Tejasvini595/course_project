#ifndef STORAGE_SERVER_H
#define STORAGE_SERVER_H

#include "../../include/common.h"

// Sentence Lock for concurrent write protection
typedef struct {
    char filename[MAX_FILENAME_LEN];
    int sentence_index;
    char locked_by[MAX_USERNAME_LEN];
    time_t lock_time;
    int is_locked;
} SentenceLock;

// Storage Server State
typedef struct {
    int id;
    char ip[INET_ADDRSTRLEN];
    int nm_port;
    int client_port;
    char storage_path[MAX_PATH_LEN];
    int nm_socket;
    int client_socket;
    SentenceLock locks[1000];
    int lock_count;
    pthread_mutex_t lock_mutex;
} StorageServerState;

// Function declarations
void init_storage_server(StorageServerState* state, const char* storage_path);
int register_with_name_server(StorageServerState* state, const char* nm_ip, int nm_port);
void* handle_client_request(void* arg);
void scan_files(StorageServerState* state, char files[][MAX_FILENAME_LEN], int* file_count);
int handle_read_file(StorageServerState* state, const char* filename, char* output, size_t max_size);
int handle_write_file(StorageServerState* state, const char* filename, const char* username, 
                      int sentence_index, int word_index, const char* content);
int handle_create_file(StorageServerState* state, const char* filename, const char* owner);
int handle_delete_file(StorageServerState* state, const char* filename);
int handle_stream_file(StorageServerState* state, int client_socket, const char* filename);
int lock_sentence(StorageServerState* state, const char* filename, int sentence_index, const char* username);
int unlock_sentence(StorageServerState* state, const char* filename, int sentence_index);
int is_sentence_locked(StorageServerState* state, const char* filename, int sentence_index, const char* username);

#endif // STORAGE_SERVER_H
