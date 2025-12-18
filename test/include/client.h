#ifndef CLIENT_H
#define CLIENT_H

#include "../../include/common.h"

// Client State
typedef struct {
    char username[MAX_USERNAME_LEN];
    char ip[INET_ADDRSTRLEN];
    int nm_socket;
    int ss_socket;
} ClientState;

// Function declarations
void init_client(ClientState* state);
int connect_to_name_server(ClientState* state, const char* nm_ip, int nm_port);
int connect_to_storage_server(ClientState* state, const char* ss_ip, int ss_port);
void parse_command(ClientState* state, const char* command);
void handle_view_command(ClientState* state, const char* args);
void handle_read_command(ClientState* state, const char* filename);
void handle_create_command(ClientState* state, const char* filename);
void handle_write_command(ClientState* state, const char* filename, int sentence_index);
void handle_delete_command(ClientState* state, const char* filename);
void handle_info_command(ClientState* state, const char* filename);
void handle_stream_command(ClientState* state, const char* filename);
void handle_list_command(ClientState* state);
void handle_access_command(ClientState* state, const char* args);
void handle_exec_command(ClientState* state, const char* filename);
void handle_undo_command(ClientState* state, const char* filename);
void display_help();

#endif // CLIENT_H
