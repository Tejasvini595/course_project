#include "../../include/storage_server.h"
#include <dirent.h>

void init_storage_server(StorageServerState* state, const char* storage_path) {
    state->lock_count = 0;
    pthread_mutex_init(&state->lock_mutex, NULL);
    strncpy(state->storage_path, storage_path, MAX_PATH_LEN - 1);
    
    // Create storage directory if it doesn't exist
    mkdir(storage_path, 0755);
    
    log_message("STORAGE_SERVER", "INFO", "Storage Server initialized");
}

void scan_files(StorageServerState* state, char files[][MAX_FILENAME_LEN], int* file_count) {
    *file_count = 0;
    DIR* dir = opendir(state->storage_path);
    if (!dir) {
        return;
    }
    
    struct dirent* entry;
    while ((entry = readdir(dir)) != NULL && *file_count < MAX_FILES_PER_SS) {
        if (entry->d_type == DT_REG) {  // Regular file
            strncpy(files[*file_count], entry->d_name, MAX_FILENAME_LEN - 1);
            (*file_count)++;
        }
    }
    closedir(dir);
}

int register_with_name_server(StorageServerState* state, const char* nm_ip, int nm_port) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return -1;
    }
    
    struct sockaddr_in nm_addr;
    memset(&nm_addr, 0, sizeof(nm_addr));
    nm_addr.sin_family = AF_INET;
    nm_addr.sin_port = htons(nm_port);
    inet_pton(AF_INET, nm_ip, &nm_addr.sin_addr);
    
    if (connect(sock, (struct sockaddr*)&nm_addr, sizeof(nm_addr)) < 0) {
        perror("connect");
        close(sock);
        return -1;
    }
    
    state->nm_socket = sock;
    
    // Send registration message
    Message msg;
    memset(&msg, 0, sizeof(Message));
    msg.operation = OP_REGISTER_SS;
    
    // Prepare storage server info in data field
    char ss_info[MAX_BUFFER_SIZE];
    char files[MAX_FILES_PER_SS][MAX_FILENAME_LEN];
    int file_count;
    scan_files(state, files, &file_count);
    
    snprintf(ss_info, sizeof(ss_info), "%s:%d:%d:%d", 
             state->ip, state->nm_port, state->client_port, file_count);
    
    for (int i = 0; i < file_count; i++) {
        strcat(ss_info, ":");
        strcat(ss_info, files[i]);
    }
    
    strncpy(msg.data, ss_info, MAX_BUFFER_SIZE - 1);
    msg.data_length = strlen(ss_info);
    
    if (send_message(sock, &msg) < 0) {
        return -1;
    }
    
    log_message("STORAGE_SERVER", "INFO", "Registered with Name Server");
    return 0;
}

int handle_create_file(StorageServerState* state, const char* filename, const char* owner) {
    char filepath[MAX_PATH_LEN];
    snprintf(filepath, sizeof(filepath), "%s/%s", state->storage_path, filename);
    
    // Check if file already exists
    if (access(filepath, F_OK) == 0) {
        return ERR_FILE_ALREADY_EXISTS;
    }
    
    FILE* file = fopen(filepath, "w");
    if (!file) {
        return ERR_SERVER_ERROR;
    }
    fclose(file);
    
    // Create metadata file
    char metadata_path[MAX_PATH_LEN];
    snprintf(metadata_path, sizeof(metadata_path), "%s/.%s.meta", state->storage_path, filename);
    FILE* meta = fopen(metadata_path, "w");
    if (meta) {
        fprintf(meta, "owner=%s\n", owner);
        fprintf(meta, "created=%ld\n", time(NULL));
        fclose(meta);
    }
    
    log_operation("STORAGE_SERVER", owner, "CREATE", filename, "local", 0, SUCCESS);
    return SUCCESS;
}

int handle_delete_file(StorageServerState* state, const char* filename) {
    char filepath[MAX_PATH_LEN];
    snprintf(filepath, sizeof(filepath), "%s/%s", state->storage_path, filename);
    
    if (unlink(filepath) < 0) {
        return ERR_FILE_NOT_FOUND;
    }
    
    // Delete metadata
    char metadata_path[MAX_PATH_LEN];
    snprintf(metadata_path, sizeof(metadata_path), "%s/.%s.meta", state->storage_path, filename);
    unlink(metadata_path);
    
    log_operation("STORAGE_SERVER", "system", "DELETE", filename, "local", 0, SUCCESS);
    return SUCCESS;
}

int handle_read_file(StorageServerState* state, const char* filename, char* output, size_t max_size) {
    char filepath[MAX_PATH_LEN];
    snprintf(filepath, sizeof(filepath), "%s/%s", state->storage_path, filename);
    
    FILE* file = fopen(filepath, "r");
    if (!file) {
        return ERR_FILE_NOT_FOUND;
    }
    
    size_t bytes_read = fread(output, 1, max_size - 1, file);
    output[bytes_read] = '\0';
    fclose(file);
    
    log_operation("STORAGE_SERVER", "system", "READ", filename, "local", 0, SUCCESS);
    return SUCCESS;
}

int handle_stream_file(StorageServerState* state, int client_socket, const char* filename) {
    char filepath[MAX_PATH_LEN];
    snprintf(filepath, sizeof(filepath), "%s/%s", state->storage_path, filename);
    
    FILE* file = fopen(filepath, "r");
    if (!file) {
        return ERR_FILE_NOT_FOUND;
    }
    
    char word[256];
    Message msg;
    
    while (fscanf(file, "%255s", word) == 1) {
        memset(&msg, 0, sizeof(Message));
        msg.operation = OP_RESPONSE;
        msg.error_code = SUCCESS;
        strncpy(msg.data, word, sizeof(msg.data) - 1);
        msg.data_length = strlen(word);
        
        if (send_message(client_socket, &msg) < 0) {
            fclose(file);
            return ERR_NETWORK_ERROR;
        }
        
        usleep(100000); // 0.1 second delay
    }
    
    // Send STOP signal
    memset(&msg, 0, sizeof(Message));
    msg.operation = OP_STOP;
    send_message(client_socket, &msg);
    
    fclose(file);
    return SUCCESS;
}

int lock_sentence(StorageServerState* state, const char* filename, int sentence_index, const char* username) {
    pthread_mutex_lock(&state->lock_mutex);
    
    // Check if already locked
    for (int i = 0; i < state->lock_count; i++) {
        if (strcmp(state->locks[i].filename, filename) == 0 &&
            state->locks[i].sentence_index == sentence_index &&
            state->locks[i].is_locked) {
            pthread_mutex_unlock(&state->lock_mutex);
            return ERR_SENTENCE_LOCKED;
        }
    }
    
    // Add new lock
    SentenceLock* lock = &state->locks[state->lock_count++];
    strncpy(lock->filename, filename, MAX_FILENAME_LEN - 1);
    lock->sentence_index = sentence_index;
    strncpy(lock->locked_by, username, MAX_USERNAME_LEN - 1);
    lock->lock_time = time(NULL);
    lock->is_locked = 1;
    
    pthread_mutex_unlock(&state->lock_mutex);
    return SUCCESS;
}

int unlock_sentence(StorageServerState* state, const char* filename, int sentence_index) {
    pthread_mutex_lock(&state->lock_mutex);
    
    for (int i = 0; i < state->lock_count; i++) {
        if (strcmp(state->locks[i].filename, filename) == 0 &&
            state->locks[i].sentence_index == sentence_index) {
            state->locks[i].is_locked = 0;
            pthread_mutex_unlock(&state->lock_mutex);
            return SUCCESS;
        }
    }
    
    pthread_mutex_unlock(&state->lock_mutex);
    return ERR_INVALID_OPERATION;
}

void* handle_client_request(void* arg) {
    int client_socket = *((int*)arg);
    free(arg);
    
    Message msg;
    while (1) {
        if (receive_message(client_socket, &msg) < 0) {
            break;
        }
        
        // Process request based on operation type
        // This will be expanded with specific handlers
    }
    
    close(client_socket);
    return NULL;
}

int main(int argc, char* argv[]) {
    if (argc < 4) {
        fprintf(stderr, "Usage: %s <nm_ip> <nm_port> <storage_path>\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    
    const char* nm_ip = argv[1];
    int nm_port = atoi(argv[2]);
    const char* storage_path = argv[3];
    
    StorageServerState state;
    memset(&state, 0, sizeof(StorageServerState));
    
    // Get local IP (simplified - using localhost for now)
    strncpy(state.ip, "127.0.0.1", INET_ADDRSTRLEN);
    state.nm_port = SS_BASE_PORT;
    state.client_port = SS_BASE_PORT + 100;
    
    init_storage_server(&state, storage_path);
    
    // Register with Name Server
    if (register_with_name_server(&state, nm_ip, nm_port) < 0) {
        fprintf(stderr, "Failed to register with Name Server\n");
        exit(EXIT_FAILURE);
    }
    
    // Start listening for client connections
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
    server_addr.sin_port = htons(state.client_port);
    
    if (bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind");
        exit(EXIT_FAILURE);
    }
    
    if (listen(server_socket, 50) < 0) {
        perror("listen");
        exit(EXIT_FAILURE);
    }
    
    char log_buf[256];
    snprintf(log_buf, sizeof(log_buf), "Storage Server listening on port %d", state.client_port);
    log_message("STORAGE_SERVER", "INFO", log_buf);
    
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
        pthread_create(&thread, NULL, handle_client_request, socket_ptr);
        pthread_detach(thread);
    }
    
    close(server_socket);
    return 0;
}
