#ifndef NAME_SERVER_H
#define NAME_SERVER_H

#include "../../include/common.h"

// File Access Control Entry
typedef struct {
    char username[MAX_USERNAME_LEN];
    AccessRight access;
} AccessControlEntry;

// File Information in Name Server
typedef struct {
    char filename[MAX_FILENAME_LEN];
    char owner[MAX_USERNAME_LEN];
    int ss_id; // Storage Server ID where file is stored
    FileMetadata metadata;
    AccessControlEntry acl[MAX_CLIENTS];
    int acl_count;
    time_t created_time;
    time_t modified_time;
} FileInfo;

// Name Server State
typedef struct {
    StorageServerInfo storage_servers[MAX_STORAGE_SERVERS];
    int ss_count;
    ClientInfo clients[MAX_CLIENTS];
    int client_count;
    FileInfo files[MAX_FILES_PER_SS * MAX_STORAGE_SERVERS];
    int file_count;
    pthread_mutex_t lock;
    int server_socket;
} NameServerState;

// Function declarations
void init_name_server(NameServerState* state);
void* handle_client_connection(void* arg);
void* handle_storage_server_connection(void* arg);
void process_client_request(NameServerState* state, int client_socket, Message* request);
int register_storage_server(NameServerState* state, StorageServerInfo* ss_info);
int register_client(NameServerState* state, ClientInfo* client_info);
int find_storage_server_for_file(NameServerState* state, const char* filename);
int check_file_access(NameServerState* state, const char* filename, const char* username, AccessRight required);
void handle_view_command(NameServerState* state, int client_socket, Message* request);
void handle_info_command(NameServerState* state, int client_socket, Message* request);
void handle_create_command(NameServerState* state, int client_socket, Message* request);
void handle_delete_command(NameServerState* state, int client_socket, Message* request);
void handle_access_control(NameServerState* state, int client_socket, Message* request);
void handle_list_users(NameServerState* state, int client_socket, Message* request);

#endif // NAME_SERVER_H
