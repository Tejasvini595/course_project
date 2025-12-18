#include "../../include/name_server.h"

NameServerState global_state;

void init_name_server(NameServerState* state) {
    state->ss_count = 0;
    state->client_count = 0;
    state->file_count = 0;
    pthread_mutex_init(&state->lock, NULL);
    log_message("NAME_SERVER", "INFO", "Name Server initialized");
}

int register_storage_server(NameServerState* state, StorageServerInfo* ss_info) {
    pthread_mutex_lock(&state->lock);
    
    if (state->ss_count >= MAX_STORAGE_SERVERS) {
        pthread_mutex_unlock(&state->lock);
        return -1;
    }
    
    ss_info->id = state->ss_count;
    ss_info->is_alive = 1;
    ss_info->last_heartbeat = time(NULL);
    memcpy(&state->storage_servers[state->ss_count], ss_info, sizeof(StorageServerInfo));
    state->ss_count++;
    
    char log_buf[256];
    snprintf(log_buf, sizeof(log_buf), "Storage Server registered: ID=%d, IP=%s, NM_Port=%d, Client_Port=%d",
             ss_info->id, ss_info->ip, ss_info->nm_port, ss_info->client_port);
    log_message("NAME_SERVER", "INFO", log_buf);
    
    pthread_mutex_unlock(&state->lock);
    return ss_info->id;
}

int register_client(NameServerState* state, ClientInfo* client_info) {
    pthread_mutex_lock(&state->lock);
    
    if (state->client_count >= MAX_CLIENTS) {
        pthread_mutex_unlock(&state->lock);
        return -1;
    }
    
    client_info->id = state->client_count;
    client_info->connected_time = time(NULL);
    memcpy(&state->clients[state->client_count], client_info, sizeof(ClientInfo));
    state->client_count++;
    
    char log_buf[256];
    snprintf(log_buf, sizeof(log_buf), "Client registered: ID=%d, Username=%s, IP=%s",
             client_info->id, client_info->username, client_info->ip);
    log_message("NAME_SERVER", "INFO", log_buf);
    
    pthread_mutex_unlock(&state->lock);
    return client_info->id;
}

int find_storage_server_for_file(NameServerState* state, const char* filename) {
    pthread_mutex_lock(&state->lock);
    
    for (int i = 0; i < state->file_count; i++) {
        if (strcmp(state->files[i].filename, filename) == 0) {
            int ss_id = state->files[i].ss_id;
            pthread_mutex_unlock(&state->lock);
            return ss_id;
        }
    }
    
    pthread_mutex_unlock(&state->lock);
    return -1;
}

int check_file_access(NameServerState* state, const char* filename, const char* username, AccessRight required) {
    pthread_mutex_lock(&state->lock);
    
    FileInfo* file = NULL;
    for (int i = 0; i < state->file_count; i++) {
        if (strcmp(state->files[i].filename, filename) == 0) {
            file = &state->files[i];
            break;
        }
    }
    
    if (!file) {
        pthread_mutex_unlock(&state->lock);
        return 0;
    }
    
    // Owner always has full access
    if (strcmp(file->owner, username) == 0) {
        pthread_mutex_unlock(&state->lock);
        return 1;
    }
    
    // Check ACL
    for (int i = 0; i < file->acl_count; i++) {
        if (strcmp(file->acl[i].username, username) == 0) {
            AccessRight granted = file->acl[i].access;
            if (required == ACCESS_READ && (granted & ACCESS_READ)) {
                pthread_mutex_unlock(&state->lock);
                return 1;
            }
            if (required == ACCESS_WRITE && (granted & ACCESS_WRITE)) {
                pthread_mutex_unlock(&state->lock);
                return 1;
            }
        }
    }
    
    pthread_mutex_unlock(&state->lock);
    return 0;
}

void handle_view_command(NameServerState* state, int client_socket, Message* request) {
    Message response;
    memset(&response, 0, sizeof(Message));
    response.operation = OP_RESPONSE;
    response.error_code = SUCCESS;
    
    pthread_mutex_lock(&state->lock);
    
    int show_all = (request->flags & 0x01);  // -a flag
    int show_details = (request->flags & 0x02);  // -l flag
    
    char output[MAX_BUFFER_SIZE] = "";
    
    for (int i = 0; i < state->file_count; i++) {
        FileInfo* file = &state->files[i];
        
        // Check if user has access or if -a flag is set
        int has_access = check_file_access(state, file->filename, request->username, ACCESS_READ);
        if (!show_all && !has_access) {
            continue;
        }
        
        if (show_details) {
            char line[512];
            snprintf(line, sizeof(line), "| %-15s | %5d | %5d | %s | %-10s |\n",
                     file->filename,
                     file->metadata.word_count,
                     file->metadata.char_count,
                     get_timestamp(),
                     file->owner);
            strcat(output, line);
        } else {
            strcat(output, "--> ");
            strcat(output, file->filename);
            strcat(output, "\n");
        }
    }
    
    pthread_mutex_unlock(&state->lock);
    
    strncpy(response.data, output, MAX_BUFFER_SIZE - 1);
    response.data_length = strlen(output);
    send_message(client_socket, &response);
}

void handle_info_command(NameServerState* state, int client_socket, Message* request) {
    Message response;
    memset(&response, 0, sizeof(Message));
    response.operation = OP_RESPONSE;
    
    pthread_mutex_lock(&state->lock);
    
    FileInfo* file = NULL;
    for (int i = 0; i < state->file_count; i++) {
        if (strcmp(state->files[i].filename, request->filename) == 0) {
            file = &state->files[i];
            break;
        }
    }
    
    if (!file) {
        response.error_code = ERR_FILE_NOT_FOUND;
        pthread_mutex_unlock(&state->lock);
        send_message(client_socket, &response);
        return;
    }
    
    char output[MAX_BUFFER_SIZE];
    snprintf(output, sizeof(output),
             "--> File: %s\n"
             "--> Owner: %s\n"
             "--> Created: %s\n"
             "--> Last Modified: %s\n"
             "--> Size: %zu bytes\n"
             "--> Access: ",
             file->filename,
             file->owner,
             ctime(&file->created_time),
             ctime(&file->modified_time),
             file->metadata.file_size);
    
    // Add access list
    char access_str[512] = "";
    snprintf(access_str, sizeof(access_str), "%s (RW)", file->owner);
    strcat(output, access_str);
    
    for (int i = 0; i < file->acl_count; i++) {
        char acl_entry[128];
        const char* perm = (file->acl[i].access == ACCESS_READWRITE) ? "RW" : "R";
        snprintf(acl_entry, sizeof(acl_entry), ", %s (%s)", file->acl[i].username, perm);
        strcat(output, acl_entry);
    }
    
    pthread_mutex_unlock(&state->lock);
    
    response.error_code = SUCCESS;
    strncpy(response.data, output, MAX_BUFFER_SIZE - 1);
    response.data_length = strlen(output);
    send_message(client_socket, &response);
}

void handle_list_users(NameServerState* state, int client_socket, Message* request) {
    Message response;
    memset(&response, 0, sizeof(Message));
    response.operation = OP_RESPONSE;
    response.error_code = SUCCESS;
    
    pthread_mutex_lock(&state->lock);
    
    char output[MAX_BUFFER_SIZE] = "";
    for (int i = 0; i < state->client_count; i++) {
        strcat(output, "--> ");
        strcat(output, state->clients[i].username);
        strcat(output, "\n");
    }
    
    pthread_mutex_unlock(&state->lock);
    
    strncpy(response.data, output, MAX_BUFFER_SIZE - 1);
    response.data_length = strlen(output);
    send_message(client_socket, &response);
}

void process_client_request(NameServerState* state, int client_socket, Message* request) {
    log_operation("NAME_SERVER", request->username, "REQUEST", request->filename, 
                  "client", 0, SUCCESS);
    
    switch (request->operation) {
        case OP_VIEW:
            handle_view_command(state, client_socket, request);
            break;
        case OP_INFO:
            handle_info_command(state, client_socket, request);
            break;
        case OP_LIST:
            handle_list_users(state, client_socket, request);
            break;
        // Add other operations here
        default:
            {
                Message response;
                memset(&response, 0, sizeof(Message));
                response.operation = OP_ERROR;
                response.error_code = ERR_INVALID_OPERATION;
                send_message(client_socket, &response);
            }
            break;
    }
}

void* handle_client_connection(void* arg) {
    int client_socket = *((int*)arg);
    free(arg);
    
    Message msg;
    while (1) {
        if (receive_message(client_socket, &msg) < 0) {
            break;
        }
        
        if (msg.operation == OP_DISCONNECT) {
            break;
        }
        
        process_client_request(&global_state, client_socket, &msg);
    }
    
    close(client_socket);
    return NULL;
}

int main(int argc, char* argv[]) {
    int port = (argc > 1) ? atoi(argv[1]) : NM_PORT;
    
    init_name_server(&global_state);
    
    int server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket < 0) {
        perror("socket");
        exit(EXIT_FAILURE);
    }
    
    int opt = 1;
    setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);
    
    if (bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind");
        exit(EXIT_FAILURE);
    }
    
    if (listen(server_socket, 50) < 0) {
        perror("listen");
        exit(EXIT_FAILURE);
    }
    
    char log_buf[256];
    snprintf(log_buf, sizeof(log_buf), "Name Server listening on port %d", port);
    log_message("NAME_SERVER", "INFO", log_buf);
    
    while (1) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_socket = accept(server_socket, (struct sockaddr*)&client_addr, &client_len);
        
        if (client_socket < 0) {
            perror("accept");
            continue;
        }
        
        int* socket_ptr = malloc(sizeof(int));
        *socket_ptr = client_socket;
        
        pthread_t thread;
        pthread_create(&thread, NULL, handle_client_connection, socket_ptr);
        pthread_detach(thread);
    }
    
    close(server_socket);
    return 0;
}
