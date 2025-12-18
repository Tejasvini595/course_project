#ifndef CLIENT_H
#define CLIENT_H

#include "../common/protocol.h"

// Client state
typedef struct {
    char username[MAX_USERNAME];
    char ip[MAX_IP];
    int nm_socket;
    char nm_ip[MAX_IP];
    int nm_port;
} Client;

// SALVIK'S PART: Core client functions
void init_client(Client *client);
int connect_to_nm(Client *client, const char *nm_ip, int nm_port);
int register_with_nm(Client *client, const char *username);

// SALVIK'S PART: Basic commands
int cmd_create(Client *client, const char *filename);
int cmd_view(Client *client, const char *flags);
int cmd_read(Client *client, const char *filename);
int cmd_delete(Client *client, const char *filename);

// Direct SS connection for operations
int connect_to_ss(const char *ss_ip, int ss_port);
int read_from_ss(int ss_socket, const char *filename, char *content, int max_size);

// ============ TEJASVINI'S PART: Advanced Commands ============
int cmd_write(Client *client, const char *filename, int sentence_index);
int cmd_undo(Client *client, const char *filename);
int cmd_info(Client *client, const char *filename);
int cmd_stream(Client *client, const char *filename);
int cmd_list_users(Client *client);
int cmd_add_access(Client *client, const char *filename, const char *username, const char *permission);
int cmd_remove_access(Client *client, const char *filename, const char *username);
int cmd_exec(Client *client, const char *filename);

// ============ BONUS FEATURES ============
// Hierarchical Folders
int cmd_create_folder(Client *client, const char *folder_path);
int cmd_move_file(Client *client, const char *src_path, const char *dest_path);
int cmd_view_folder(Client *client, const char *folder_path);

// Access Requests
int cmd_request_access(Client *client, const char *filename, const char *permission);
int cmd_approve_access(Client *client, const char *filename, const char *requester);
int cmd_deny_access(Client *client, const char *filename, const char *requester);
int cmd_list_access_requests(Client *client);

// Checkpoints
int cmd_checkpoint(Client *client, const char *filename, const char *tag);
int cmd_view_checkpoint(Client *client, const char *filename, const char *tag);
int cmd_revert(Client *client, const char *filename, const char *tag);
int cmd_list_checkpoints(Client *client, const char *filename);
// ============ END TEJASVINI'S PART ============

// Utility functions
void parse_command(const char *input, char *command, char *arg1, char *arg2, char *arg3);
void print_help();
void run_interactive_mode(Client *client);
void check_nm_connection(int bytes_read, const char *operation);

#endif // CLIENT_H
