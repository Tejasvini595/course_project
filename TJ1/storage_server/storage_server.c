#include "storage_server.h"
#include "../common/utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <errno.h>
#include <ctype.h>
#include <dirent.h>
#include <time.h>

// Helper structure for parsing words with spacing information
typedef struct {
    char text[WORD_SIZE];
    int trailing_spaces;
} WordWithSpaces;

// Forward declarations
int move_words_to_next_sentence(StorageServer *ss, const char *filename, int sentence_index, int from_word_index);
int write_to_sentence_with_spaces(StorageServer *ss, const char *filename, int sentence_index,
                                   int word_index, WordWithSpaces *words, int word_count, int client_socket);
void rollback_uncommitted_changes(StorageServer *ss, int client_socket);
void reparse_file_sentences(FileData *file);

// Helper functions for sentence mutex management
static inline void init_sentence_mutex(Sentence *sentence) {
    pthread_mutex_init(&sentence->sentence_mutex, NULL);
    sentence->shadow_words = NULL;
    sentence->shadow_word_count = 0;
    sentence->shadow_word_capacity = 0;
    sentence->shadow_delimiter = '\0';
    sentence->locked_by_client = -1;
}

static inline void destroy_sentence_mutex(Sentence *sentence) {
    // Free shadow buffer if it exists
    if (sentence->shadow_words) {
        free(sentence->shadow_words);
        sentence->shadow_words = NULL;
    }
    pthread_mutex_destroy(&sentence->sentence_mutex);
}



void init_storage_server(StorageServer *ss, const char *ss_id, const char *ip,
                         int nm_port, int client_port, const char *storage_path) {
    memset(ss, 0, sizeof(StorageServer));
    
    safe_strncpy(ss->ss_id, ss_id, sizeof(ss->ss_id));
    safe_strncpy(ss->ip, ip, sizeof(ss->ip));
    ss->nm_port = nm_port;
    ss->client_port = client_port;
    safe_strncpy(ss->storage_path, storage_path, sizeof(ss->storage_path));
    ss->running = 1;
    
    pthread_mutex_init(&ss->files_mutex, NULL);
    
    // ============ TEJASVINI'S PART: Initialize Backup Mutex ============
    pthread_mutex_init(&ss->backup_mutex, NULL);
    // ============ END TEJASVINI'S PART ============
    
    // Create storage directory if it doesn't exist
    ensure_directory_exists(storage_path);
    
    // ============ PERSISTENCE: Create metadata directory and load existing files ============
    ensure_metadata_directory(ss);
    load_all_files_on_startup(ss);
    // ============ END PERSISTENCE ============
    
    char log_path[MAX_PATH];
    snprintf(log_path, sizeof(log_path), "%s/ss_logs.txt", storage_path);
    init_logging(ss_id, log_path);
    
    log_message(LOG_INFO, "Storage Server %s initialized at %s:%d (client_port=%d)", 
                ss_id, ip, nm_port, client_port);
}

int connect_to_nm(StorageServer *ss, const char *nm_ip, int nm_port) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        log_message(LOG_ERROR, "Failed to create socket: %s", strerror(errno));
        return -1;
    }
    
    struct sockaddr_in nm_addr;
    nm_addr.sin_family = AF_INET;   
    nm_addr.sin_port = htons(nm_port);
    
    if (inet_pton(AF_INET, nm_ip, &nm_addr.sin_addr) <= 0) {
        log_message(LOG_ERROR, "Invalid NM address: %s", nm_ip);
        close(sock);
        return -1;
    }
    
    if (connect(sock, (struct sockaddr *)&nm_addr, sizeof(nm_addr)) < 0) {
        log_message(LOG_ERROR, "Failed to connect to NM at %s:%d - %s", 
                   nm_ip, nm_port, strerror(errno));
        close(sock);
        return -1;
    }
    
    ss->nm_socket = sock;
    
    // Send registration message
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_SS_REGISTER;
    msg.header.length = 0;
    strcpy(msg.header.username, "SYSTEM");
    strcpy(msg.header.filename, "NONE");
    
    // ============ PERSISTENCE: Report actual file count ============
    int file_count = ss->file_count;  // Already loaded from disk
    // ============ END PERSISTENCE ============
    
    snprintf(msg.data, sizeof(msg.data), "%s|%s|%d|%d|%d",
             ss->ss_id, ss->ip, ss->nm_port, ss->client_port, file_count);
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(sock, buffer, strlen(buffer), 0) < 0) {
        log_message(LOG_ERROR, "Failed to send registration: %s", strerror(errno));
        close(sock);
        return -1;
    }
    
    // Wait for acknowledgement
    int bytes_read = recv(sock, buffer, sizeof(buffer) - 1, 0);
    log_message(LOG_DEBUG, "Received %d bytes from NM", bytes_read);
    if (bytes_read > 0) {
        buffer[bytes_read] = '\0';
        log_message(LOG_DEBUG, "Response from NM: %s", buffer);
        Message response;
        if (deserialize_message(buffer, &response) == 0) {
            log_message(LOG_DEBUG, "Deserialized response type: %d", response.header.type);
            if (response.header.type == MSG_SUCCESS) {
                log_message(LOG_INFO, "Successfully registered with Name Server");
                return 0;
            } else {
                log_message(LOG_ERROR, "Registration rejected by NM, type=%d", response.header.type);
            }
        } else {
            log_message(LOG_ERROR, "Failed to deserialize NM response");
        }
    } else {
        log_message(LOG_ERROR, "No response from NM (bytes_read=%d): %s", bytes_read, strerror(errno));
    }
    
    log_message(LOG_ERROR, "Registration with NM failed");
    return -1;
}

int send_file_list_to_nm(StorageServer *ss) {
    if (ss->file_count == 0) {
        return 0;
    }
    
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_SS_FILE_LIST;
    
    char *ptr = msg.data;
    int remaining = sizeof(msg.data);
    
    for (int i = 0; i < ss->file_count && remaining > 0; i++) {
        int written = snprintf(ptr, remaining, "%s|", ss->files[i].filename);
        ptr += written;
        remaining -= written;
    }
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    send(ss->nm_socket, buffer, strlen(buffer), 0);
    
    return 0;
}



void* handle_nm_commands(void *arg) {
    StorageServer *ss = (StorageServer *)arg;
    char buffer[MAX_BUFFER_SIZE];
    
    // Set timeout on recv() to detect connection issues
    struct timeval timeout;
    timeout.tv_sec = 30;  // 30 second timeout
    timeout.tv_usec = 0;
    setsockopt(ss->nm_socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    
    while (ss->running) {
        int bytes_read = recv(ss->nm_socket, buffer, sizeof(buffer) - 1, 0);
        if (bytes_read < 0) {
            if (errno == EWOULDBLOCK || errno == EAGAIN) {
                // Timeout - this is normal, just continue
                continue;
            }
            log_message(LOG_ERROR, "Error reading from Name Server: %s", strerror(errno));
            log_message(LOG_ERROR, "Name Server connection lost. Storage Server cannot operate without Name Server.");
            log_message(LOG_ERROR, "Shutting down...");
            ss->running = 0;
            exit(1);
        }
        if (bytes_read == 0) {
            log_message(LOG_ERROR, "Name Server disconnected (connection closed)");
            log_message(LOG_ERROR, "Storage Server cannot operate without Name Server. Shutting down...");
            ss->running = 0;
            exit(1);
        }
        
        buffer[bytes_read] = '\0';
        
        // Handle heartbeat PING messages
        if (bytes_read == 4 && strncmp(buffer, "PING", 4) == 0) {
            // Just a heartbeat, ignore
            continue;
        }
        
        Message msg;
        if (deserialize_message(buffer, &msg) != 0) {
            continue;
        }
        
        log_message(LOG_INFO, "Command from NM: %s for file '%s'", 
                   message_type_to_string(msg.header.type), msg.header.filename);
        
        Message response;
        memset(&response, 0, sizeof(response));
        
        switch (msg.header.type) {
            case MSG_SS_CREATE:
                log_message(LOG_INFO, "SS %s: CREATE request for file '%s' by '%s'", 
                           ss->ss_id, msg.header.filename, msg.header.username);
                
                // Check if this is a checkpoint creation (msg.data starts with "CHECKPOINT|")
                if (strncmp(msg.data, "CHECKPOINT|", 11) == 0) {
                    // Parse: CHECKPOINT|original_file|checkpoint_file|tag
                    char original_file[MAX_FILENAME];
                    char checkpoint_file[MAX_FILENAME];
                    char tag[64];
                    
                    if (sscanf(msg.data, "CHECKPOINT|%255[^|]|%255[^|]|%63s", 
                               original_file, checkpoint_file, tag) == 3) {
                        
                        log_message(LOG_INFO, "SS %s: Creating checkpoint '%s' for file '%s'", 
                                   ss->ss_id, tag, original_file);
                        
                        // Read current content of original file
                        char content[MAX_BUFFER_SIZE];
                        if (read_file_content(ss, original_file, content, sizeof(content)) == 0) {
                            // Create checkpoint file and write content
                            if (create_file(ss, checkpoint_file, msg.header.username) == 0) {
                                // Find the checkpoint file and write the content
                                pthread_mutex_lock(&ss->files_mutex);
                                FileData *cp_file = NULL;
                                for (int i = 0; i < ss->file_count; i++) {
                                    if (strcmp(ss->files[i].filename, checkpoint_file) == 0) {
                                        cp_file = &ss->files[i];
                                        break;
                                    }
                                }
                                
                                if (cp_file) {
                                    // Parse content into sentences
                                    parse_file_to_sentences(cp_file, content);
                                    save_file_to_disk(ss, cp_file);
                                    pthread_mutex_unlock(&ss->files_mutex);
                                    
                                    response.header.type = MSG_SS_ACK;
                                    snprintf(response.data, sizeof(response.data), 
                                            "Checkpoint created successfully");
                                    log_message(LOG_INFO, "SS %s: Checkpoint '%s' created", 
                                               ss->ss_id, tag);
                                } else {
                                    pthread_mutex_unlock(&ss->files_mutex);
                                    response.header.type = MSG_ERROR;
                                    snprintf(response.data, sizeof(response.data), 
                                            "Failed to initialize checkpoint file");
                                }
                            } else {
                                response.header.type = MSG_ERROR;
                                snprintf(response.data, sizeof(response.data), 
                                        "Failed to create checkpoint file");
                            }
                        } else {
                            response.header.type = MSG_ERROR;
                            snprintf(response.data, sizeof(response.data), 
                                    "Failed to read original file");
                            log_message(LOG_ERROR, "SS %s: Failed to read '%s' for checkpoint", 
                                       ss->ss_id, original_file);
                        }
                    } else {
                        response.header.type = MSG_ERROR;
                        snprintf(response.data, sizeof(response.data), 
                                "Invalid checkpoint format");
                    }
                } else if (strncmp(msg.data, "REVERT|", 7) == 0) {
                    // Parse: REVERT|original_file|checkpoint_file
                    char original_file[MAX_FILENAME];
                    char checkpoint_file[MAX_FILENAME];
                    
                    if (sscanf(msg.data, "REVERT|%255[^|]|%255s", 
                               original_file, checkpoint_file) == 2) {
                        
                        log_message(LOG_INFO, "SS %s: Reverting file '%s' from checkpoint '%s'", 
                                   ss->ss_id, original_file, checkpoint_file);
                        
                        // Read checkpoint content
                        char content[MAX_BUFFER_SIZE];
                        if (read_file_content(ss, checkpoint_file, content, sizeof(content)) == 0) {
                            // Find the original file and replace its content
                            pthread_mutex_lock(&ss->files_mutex);
                            FileData *orig_file = NULL;
                            for (int i = 0; i < ss->file_count; i++) {
                                if (strcmp(ss->files[i].filename, original_file) == 0) {
                                    orig_file = &ss->files[i];
                                    break;
                                }
                            }
                            
                            if (orig_file) {
                                // Clear existing content
                                for (int i = 0; i < orig_file->sentence_count; i++) {
                                    free(orig_file->sentences[i].words);
                                }
                                orig_file->sentence_count = 0;
                                
                                // Parse checkpoint content into original file
                                parse_file_to_sentences(orig_file, content);
                                save_file_to_disk(ss, orig_file);
                                pthread_mutex_unlock(&ss->files_mutex);
                                
                                response.header.type = MSG_SS_ACK;
                                snprintf(response.data, sizeof(response.data), 
                                        "File reverted successfully");
                                log_message(LOG_INFO, "SS %s: File '%s' reverted", 
                                           ss->ss_id, original_file);
                            } else {
                                pthread_mutex_unlock(&ss->files_mutex);
                                response.header.type = MSG_ERROR;
                                snprintf(response.data, sizeof(response.data), 
                                        "Original file not found");
                            }
                        } else {
                            response.header.type = MSG_ERROR;
                            snprintf(response.data, sizeof(response.data), 
                                    "Failed to read checkpoint file");
                        }
                    } else {
                        response.header.type = MSG_ERROR;
                        snprintf(response.data, sizeof(response.data), 
                                "Invalid revert format");
                    }
                } else {
                    // Regular file creation
                    if (create_file(ss, msg.header.filename, msg.header.username) == 0) {
                        response.header.type = MSG_SS_ACK;
                        snprintf(response.data, sizeof(response.data), "File created");
                        log_message(LOG_INFO, "SS %s: File '%s' created successfully", 
                                   ss->ss_id, msg.header.filename);
                    } else {
                        response.header.type = MSG_ERROR;
                        snprintf(response.data, sizeof(response.data), "Failed to create file");
                        log_message(LOG_ERROR, "SS %s: Failed to create file '%s'", 
                                   ss->ss_id, msg.header.filename);
                    }
                }
                break;
                
            case MSG_SS_DELETE:
                if (delete_file(ss, msg.header.filename) == 0) {
                    response.header.type = MSG_SS_ACK;
                    snprintf(response.data, sizeof(response.data), "File deleted");
                } else {
                    response.header.type = MSG_ERROR;
                    snprintf(response.data, sizeof(response.data), "Failed to delete file");
                }
                break;
                
            // ============ TEJASVINI'S PART: UNDO Implementation ============
            case MSG_SS_UNDO:
                log_message(LOG_INFO, "SS %s: UNDO request for file '%s' by '%s'", 
                           ss->ss_id, msg.header.filename, msg.header.username);
                if (undo_file_changes(ss, msg.header.filename) == 0) {
                    response.header.type = MSG_SUCCESS;
                    snprintf(response.data, sizeof(response.data), "Undo Successful!");
                    log_message(LOG_INFO, "SS %s: File '%s' undo completed", 
                               ss->ss_id, msg.header.filename);
                } else {
                    response.header.type = MSG_ERROR;
                    snprintf(response.data, sizeof(response.data), "ERROR: Undo failed - no backup available or file not found");
                    log_message(LOG_ERROR, "SS %s: Failed to undo file '%s'", 
                               ss->ss_id, msg.header.filename);
                }
                break;
            // ============ END TEJASVINI'S PART ============
                
            // ============ TEJASVINI'S PART: INFO Implementation ============
            case MSG_SS_GET_INFO:
                log_message(LOG_INFO, "SS %s: INFO request for file '%s' by '%s'", 
                           ss->ss_id, msg.header.filename, msg.header.username);
                if (get_file_info(ss, msg.header.filename, response.data, sizeof(response.data)) == 0) {
                    response.header.type = MSG_SUCCESS;
                    log_message(LOG_INFO, "SS %s: File '%s' info retrieved", 
                               ss->ss_id, msg.header.filename);
                } else {
                    response.header.type = MSG_ERROR;
                    snprintf(response.data, sizeof(response.data), "ERROR: File not found");
                    log_message(LOG_ERROR, "SS %s: Failed to get info for file '%s'", 
                               ss->ss_id, msg.header.filename);
                }
                break;
            // ============ END TEJASVINI'S PART ============
            
            // ============ FILE EXECUTION: GET_CONTENT Implementation ============
            case MSG_SS_GET_CONTENT:
                log_message(LOG_INFO, "SS %s: GET_CONTENT request for file '%s' by '%s'", 
                           ss->ss_id, msg.header.filename, msg.header.username);
                
                // Clear response data buffer to avoid garbage
                memset(response.data, 0, sizeof(response.data));
                
                // For checkpoint files, load fresh from disk instead of using in-memory structure
                if (strstr(msg.header.filename, ".checkpoint_") != NULL) {
                    char file_path[MAX_PATH];
                    snprintf(file_path, sizeof(file_path), "%s/%s", ss->storage_path, msg.header.filename);
                    
                    FILE *fp = fopen(file_path, "r");
                    if (fp) {
                        size_t bytes = fread(response.data, 1, sizeof(response.data) - 1, fp);
                        response.data[bytes] = '\0';
                        fclose(fp);
                        response.header.type = MSG_SUCCESS;
                        log_message(LOG_INFO, "SS %s: Checkpoint file '%s' content loaded from disk (%zu bytes)", 
                                   ss->ss_id, msg.header.filename, bytes);
                    } else {
                        response.header.type = MSG_ERROR;
                        snprintf(response.data, sizeof(response.data), "ERROR: Failed to read checkpoint file from disk");
                        log_message(LOG_ERROR, "SS %s: Failed to read checkpoint file '%s' from disk", 
                                   ss->ss_id, msg.header.filename);
                    }
                } else {
                    // Regular files: use in-memory structure
                    if (get_file_content(ss, msg.header.filename, response.data, sizeof(response.data)) == 0) {
                        response.header.type = MSG_SUCCESS;
                        log_message(LOG_INFO, "SS %s: File '%s' content retrieved", 
                                   ss->ss_id, msg.header.filename);
                    } else {
                        response.header.type = MSG_ERROR;
                        snprintf(response.data, sizeof(response.data), "ERROR: File not found or read failed");
                        log_message(LOG_ERROR, "SS %s: Failed to get content for file '%s'", 
                                   ss->ss_id, msg.header.filename);
                    }
                }
                break;
            // ============ END FILE EXECUTION ============
            
            // ============ HIERARCHICAL FOLDERS: RENAME Implementation ============
            case MSG_RENAME_FILE: {
                const char *old_name = msg.header.filename;
                const char *new_name = msg.data;
                
                log_message(LOG_INFO, "SS %s: RENAME request for file '%s' to '%s'", 
                           ss->ss_id, old_name, new_name);
                
                // Find the file in memory
                pthread_mutex_lock(&ss->files_mutex);
                FileData *file = NULL;
                int file_index = -1;
                for (int i = 0; i < ss->file_count; i++) {
                    if (strcmp(ss->files[i].filename, old_name) == 0) {
                        file = &ss->files[i];
                        file_index = i;
                        break;
                    }
                }
                
                if (!file) {
                    pthread_mutex_unlock(&ss->files_mutex);
                    response.header.type = MSG_ERROR;
                    snprintf(response.data, sizeof(response.data), "ERROR: File not found");
                    log_message(LOG_ERROR, "SS %s: File '%s' not found for rename", ss->ss_id, old_name);
                    break;
                }
                
                // Rename the physical file on disk
                char old_path[MAX_PATH];
                char new_path[MAX_PATH];
                snprintf(old_path, sizeof(old_path), "%s/%s", ss->storage_path, old_name);
                snprintf(new_path, sizeof(new_path), "%s/%s", ss->storage_path, new_name);
                
                // Create parent directories for new_path if they don't exist
                char dir_path[MAX_PATH];
                safe_strncpy(dir_path, new_path, sizeof(dir_path));
                char *last_slash = strrchr(dir_path, '/');
                if (last_slash && last_slash != dir_path) {
                    *last_slash = '\0'; // Truncate to get directory path
                    
                    // Create directory recursively (like mkdir -p)
                    char temp_path[MAX_PATH];
                    safe_strncpy(temp_path, dir_path, sizeof(temp_path));
                    
                    for (char *p = temp_path + 1; *p; p++) {
                        if (*p == '/') {
                            *p = '\0';
                            mkdir(temp_path, 0755); // Create intermediate dir (ignore errors if exists)
                            *p = '/';
                        }
                    }
                    mkdir(temp_path, 0755); // Create final dir
                }
                
                if (rename(old_path, new_path) != 0) {
                    pthread_mutex_unlock(&ss->files_mutex);
                    response.header.type = MSG_ERROR;
                    snprintf(response.data, sizeof(response.data), "ERROR: Failed to rename file: %s", strerror(errno));
                    log_message(LOG_ERROR, "SS %s: Failed to rename '%s' to '%s': %s", 
                               ss->ss_id, old_name, new_name, strerror(errno));
                    break;
                }
                
                // Rename metadata file
                char old_meta_path[MAX_PATH];
                char new_meta_path[MAX_PATH];
                get_metadata_path(ss, old_name, old_meta_path, sizeof(old_meta_path));
                get_metadata_path(ss, new_name, new_meta_path, sizeof(new_meta_path));
                rename(old_meta_path, new_meta_path); // Non-critical if it fails
                
                // Update in-memory filename
                safe_strncpy(file->filename, new_name, sizeof(file->filename));
                
                pthread_mutex_unlock(&ss->files_mutex);
                
                response.header.type = MSG_SS_ACK;
                snprintf(response.data, sizeof(response.data), "File renamed successfully");
                log_message(LOG_INFO, "SS %s: File '%s' renamed to '%s'", ss->ss_id, old_name, new_name);
                break;
            }
            // ============ END HIERARCHICAL FOLDERS ============
                
            default:
                log_message(LOG_WARN, "Unknown command type: %d", msg.header.type);
                continue;
        }
        
        serialize_message(&response, buffer, sizeof(buffer));
        int sent = send(ss->nm_socket, buffer, strlen(buffer), 0);
        log_message(LOG_DEBUG, "Sent response to NM: %d bytes (type=%s)", sent, message_type_to_string(response.header.type));
    }
    
    return NULL;
}

// Thread wrapper for handling client connections concurrently
void* handle_client_thread(void *arg) {
    ClientThreadArgs *args = (ClientThreadArgs *)arg;
    StorageServer *ss = args->ss;
    int client_socket = args->client_socket;
    char *client_ip = args->client_ip;
    int client_port = args->client_port;
    
    log_message(LOG_INFO, "[CLIENT %s:%d fd=%d] Connection established, starting request handler", 
                client_ip, client_port, client_socket);
    
    // Free the args structure
    free(args);
    
    // Handle the client request
    log_message(LOG_DEBUG, "[CLIENT fd=%d] Processing client requests", client_socket);
    handle_client_request(ss, client_socket);
    
    // Rollback any uncommitted changes before disconnect
    log_message(LOG_DEBUG, "[CLIENT fd=%d] Rolling back any uncommitted changes", client_socket);
    rollback_uncommitted_changes(ss, client_socket);
    
    log_message(LOG_INFO, "[CLIENT %s:%d fd=%d] Connection closed", 
                client_ip, client_port, client_socket);
    
    // Close the socket when done
    close(client_socket);
    
    return NULL;
}

void* handle_client_connections(void *arg) {
    StorageServer *ss = (StorageServer *)arg;
    
    log_message(LOG_DEBUG, "Starting client connection handler thread for port %d", ss->client_port);
    
    int server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock < 0) {
        log_message(LOG_ERROR, "Failed to create client socket: %s", strerror(errno));
        ss->running = 0;
        return NULL;
    }
    
    log_message(LOG_DEBUG, "Created client socket fd=%d", server_sock);
    
    int opt = 1;
    if (setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        log_message(LOG_WARN, "Failed to set SO_REUSEADDR: %s", strerror(errno));
    }
    
    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(ss->client_port);
    
    log_message(LOG_DEBUG, "Attempting to bind to 0.0.0.0:%d", ss->client_port);
    
    if (bind(server_sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        log_message(LOG_ERROR, "Failed to bind client socket to port %d: %s (errno=%d)", 
                   ss->client_port, strerror(errno), errno);
        log_message(LOG_ERROR, "Port may be in use. Check with: lsof -i :%d", ss->client_port);
        close(server_sock);
        ss->running = 0;
        return NULL;
    }
    
    log_message(LOG_DEBUG, "Successfully bound to port %d", ss->client_port);
    
    if (listen(server_sock, 10) < 0) {
        log_message(LOG_ERROR, "Failed to listen on client socket: %s", strerror(errno));
        close(server_sock);
        ss->running = 0;
        return NULL;
    }
    
    log_message(LOG_INFO, "✓ Storage Server listening for clients on port %d", ss->client_port);
    
    while (ss->running) {
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
        int client_sock = accept(server_sock, (struct sockaddr *)&client_addr, &addr_len);
        
        if (client_sock < 0) {
            continue;
        }
        
        char client_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, sizeof(client_ip));
        int client_port = ntohs(client_addr.sin_port);
        log_message(LOG_INFO, "Client connected from %s:%d (fd=%d)", client_ip, client_port, client_sock);
        
        // Create a thread to handle this client concurrently
        pthread_t client_thread;
        ClientThreadArgs *args = malloc(sizeof(ClientThreadArgs));
        args->ss = ss;
        args->client_socket = client_sock;
        strncpy(args->client_ip, client_ip, INET_ADDRSTRLEN);
        args->client_port = client_port;
        
        if (pthread_create(&client_thread, NULL, handle_client_thread, args) != 0) {
            log_message(LOG_ERROR, "Failed to create client handler thread: %s", strerror(errno));
            close(client_sock);
            free(args);
            continue;
        }
        
        // Detach thread so it cleans up automatically when done
        pthread_detach(client_thread);
    }
    
    close(server_sock);
    return NULL;
}

void handle_client_request(StorageServer *ss, int client_socket) {
    char buffer[MAX_BUFFER_SIZE];
    
    // Keep connection open for multiple messages
    while (1) {
        int bytes_read = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
        
        if (bytes_read <= 0) {
            return;
        }
        
        buffer[bytes_read] = '\0';
        Message msg;
        
        if (deserialize_message(buffer, &msg) != 0) {
            log_message(LOG_ERROR, "Failed to parse client request");
            continue;
        }
        
        log_message(LOG_INFO, "Client request: %s for file '%s'", 
                   message_type_to_string(msg.header.type), msg.header.filename);
        
        switch (msg.header.type) {
            case MSG_CLIENT_READ: {
                log_message(LOG_INFO, "[CLIENT fd=%d] READ request for file '%s'", client_socket, msg.header.filename);
                
                char content[MAX_BUFFER_SIZE];
                if (read_file_content(ss, msg.header.filename, content, sizeof(content)) == 0) {
                    log_message(LOG_DEBUG, "[CLIENT fd=%d] READ success: %zu bytes returned", client_socket, strlen(content));
                    Message response;
                    memset(&response, 0, sizeof(response));
                    response.header.type = MSG_RESPONSE;
                    safe_strncpy(response.data, content, sizeof(response.data));
                    
                    serialize_message(&response, buffer, sizeof(buffer));
                    send(client_socket, buffer, strlen(buffer), 0);
                } else {
                    log_message(LOG_WARN, "[CLIENT fd=%d] READ failed: File '%s' not found", client_socket, msg.header.filename);
                    Message err;
                    memset(&err, 0, sizeof(err));
                    err.header.type = MSG_ERROR;
                    snprintf(err.data, sizeof(err.data), "File not found");
                    serialize_message(&err, buffer, sizeof(buffer));
                    send(client_socket, buffer, strlen(buffer), 0);
                }
                // Close connection after READ
                return;
            }
            
            // ============ TEJASVINI'S PART: STREAM Implementation ============
            case MSG_CLIENT_STREAM: {
                log_message(LOG_INFO, "[CLIENT fd=%d] STREAM request for file '%s'", client_socket, msg.header.filename);
                
                pthread_mutex_lock(&ss->files_mutex);
                
                FileData *file = NULL;
                for (int i = 0; i < ss->file_count; i++) {
                    if (strcmp(ss->files[i].filename, msg.header.filename) == 0) {
                        file = &ss->files[i];
                        break;
                    }
                }
                
                if (!file) {
                    pthread_mutex_unlock(&ss->files_mutex);
                    Message err;
                    memset(&err, 0, sizeof(err));
                    err.header.type = MSG_ERROR;
                    snprintf(err.data, sizeof(err.data), "File not found");
                    serialize_message(&err, buffer, sizeof(buffer));
                    send(client_socket, buffer, strlen(buffer), 0);
                    return;
                }
                
                // Update accessed time
                file->accessed_time = time(NULL);
                save_file_metadata(ss, file);
                
                // Acquire read lock (allows concurrent readers)
                pthread_rwlock_rdlock(&file->file_rwlock);
                
                // Release global files_mutex - we only need file-level read lock
                pthread_mutex_unlock(&ss->files_mutex);
                
                // Send words one by one with 0.1 second delay
                for (int i = 0; i < file->sentence_count; i++) {
                    Sentence *sent = &file->sentences[i];
                    for (int j = 0; j < sent->word_count; j++) {
                        Message word_msg;
                        memset(&word_msg, 0, sizeof(word_msg));
                        word_msg.header.type = MSG_DATA_PACKET;
                        safe_strncpy(word_msg.data, sent->words[j].text, sizeof(word_msg.data));
                        
                        char word_buffer[MAX_BUFFER_SIZE];
                        serialize_message(&word_msg, word_buffer, sizeof(word_buffer));
                        int sent_bytes = send(client_socket, word_buffer, strlen(word_buffer), 0);
                        if (sent_bytes < 0) {
                            log_message(LOG_ERROR, "Failed to send word during stream: %s", strerror(errno));
                            pthread_rwlock_unlock(&file->file_rwlock);
                            return;
                        }
                        
                        // 0.1 second delay between words
                        usleep(100000); // 100,000 microseconds = 0.1 seconds
                        
                        // Send space after each word (except last word of last sentence)
                        if (i < file->sentence_count - 1 || j < sent->word_count - 1) 
                        {
                            Message space_msg;
                            memset(&space_msg, 0, sizeof(space_msg));
                            space_msg.header.type = MSG_DATA_PACKET;
                            safe_strncpy(space_msg.data, " ", sizeof(space_msg.data));
                            
                            char space_buffer[MAX_BUFFER_SIZE];
                            serialize_message(&space_msg, space_buffer, sizeof(space_buffer));
                            send(client_socket, space_buffer, strlen(space_buffer), 0);
                            usleep(100000);
                        }
                    }
                    
                    // Send delimiter if present
                    if (sent->delimiter != '\0') {
                        Message delim_msg;
                        memset(&delim_msg, 0, sizeof(delim_msg));
                        delim_msg.header.type = MSG_DATA_PACKET;
                        snprintf(delim_msg.data, sizeof(delim_msg.data), "%c", sent->delimiter);
                        
                        char delim_buffer[MAX_BUFFER_SIZE];
                        serialize_message(&delim_msg, delim_buffer, sizeof(delim_buffer));
                        send(client_socket, delim_buffer, strlen(delim_buffer), 0);
                        usleep(100000);
                    }
                }
                
                // Send STOP packet to indicate end of stream
                Message stop_msg;
                memset(&stop_msg, 0, sizeof(stop_msg));
                stop_msg.header.type = MSG_STOP_PACKET;
                safe_strncpy(stop_msg.data, "STOP", sizeof(stop_msg.data));
                
                serialize_message(&stop_msg, buffer, sizeof(buffer));
                send(client_socket, buffer, strlen(buffer), 0);
                
                pthread_rwlock_unlock(&file->file_rwlock);
                
                log_message(LOG_INFO, "Completed streaming file '%s'", msg.header.filename);
                return;
            }
            // ============ END TEJASVINI'S PART ============
        
        case MSG_CLIENT_WRITE: {
            // ============ TEJASVINI'S PART: Create backup BEFORE first write ============
            // Create backup of original file before any modifications
            create_backup(ss, msg.header.filename);
            // ============ END TEJASVINI'S PART ============
            
            // Parse: sentence_index|word_index|content
            int sentence_index, word_index;
            char content[MAX_BUFFER_SIZE];
            
            if (sscanf(msg.data, "%d|%d|%[^\n]", &sentence_index, &word_index, content) == 3) {
                // Convert from 1-based (user input) to 0-based (array index)
                // User types "1" to mean "first position" which is index 0
                if (word_index > 0) {
                    word_index--;
                }
                
                log_message(LOG_INFO, "WRITE to file '%s' sentence %d word_index %d content='%s'", 
                           msg.header.filename, sentence_index, word_index, content);
                
                // Simple approach: Just split by spaces and insert words at the specified position
                // Delimiters (. ! ?) stay attached to words for now
                // We'll reparse the entire file structure when ETIRW is received
                
                WordWithSpaces parsed_words[MAX_WORDS_PER_SENTENCE];
                int word_count = 0;
                
                // Split content by spaces only - delimiters stay in words
                char content_copy[MAX_CONTENT];
                safe_strncpy(content_copy, content, sizeof(content_copy));
                
                char *token = strtok(content_copy, " \t");
                while (token != NULL && word_count < MAX_WORDS_PER_SENTENCE) {
                    safe_strncpy(parsed_words[word_count].text, token, WORD_SIZE);
                    parsed_words[word_count].trailing_spaces = 1;  // Default single space
                    word_count++;
                    token = strtok(NULL, " \t");
                }
                
                // Insert words using shadow buffer (maintains sentence-level locking)
                int result = write_to_sentence_with_spaces(ss, msg.header.filename, sentence_index,
                                                          word_index, parsed_words, word_count, client_socket);
                
                // Send acknowledgment
                Message ack;
                memset(&ack, 0, sizeof(ack));
                
                if (result == -3) {
                    ack.header.type = MSG_ERROR;
                    snprintf(ack.data, sizeof(ack.data), "ERROR: Sentence is locked by another client");
                    log_message(LOG_WARN, "WRITE rejected: sentence locked");
                } else if (result == -2) {
                    ack.header.type = MSG_ERROR;
                    snprintf(ack.data, sizeof(ack.data), "Sentence index out of range.");
                    log_message(LOG_WARN, "WRITE rejected: missing delimiter");
                } else if (result != 0) {
                    ack.header.type = MSG_ERROR;
                    snprintf(ack.data, sizeof(ack.data), "Sentence index out of range.");
                    log_message(LOG_WARN, "WRITE rejected: invalid index");
                } else {
                    ack.header.type = MSG_SS_ACK;
                    safe_strncpy(ack.data, "ACK", sizeof(ack.data));
                    log_message(LOG_DEBUG, "WRITE completed successfully");
                }
                
                serialize_message(&ack, buffer, sizeof(buffer));
                int sent = send(client_socket, buffer, strlen(buffer), 0);
                if (sent < 0) {
                    log_message(LOG_ERROR, "Failed to send WRITE response: %s", strerror(errno));
                    return;
                }
                log_message(LOG_DEBUG, "Sent WRITE response (%d bytes, type=%s)", sent, message_type_to_string(ack.header.type));
            } else {
                log_message(LOG_ERROR, "Invalid WRITE format: %s", msg.data);
            }
            break;
        }
        
        case MSG_STOP_PACKET: {
            // Commit the write
            log_message(LOG_INFO, "Committing write to file '%s'", msg.header.filename);
            commit_write(ss, msg.header.filename, client_socket);
            
            Message response;
            memset(&response, 0, sizeof(response));
            response.header.type = MSG_SUCCESS;
            snprintf(response.data, sizeof(response.data), "Write committed");
            serialize_message(&response, buffer, sizeof(buffer));
            send(client_socket, buffer, strlen(buffer), 0);
            // Close connection after commit
            return;
        }
        
        default:
            log_message(LOG_WARN, "Unknown client request type: %d", msg.header.type);
            break;
        }
    }
}


int create_file(StorageServer *ss, const char *filename, const char *owner) 
{
    pthread_mutex_lock(&ss->files_mutex);
    
    // Check if file already exists
    for (int i = 0; i < ss->file_count; i++) {
        if (strcmp(ss->files[i].filename, filename) == 0) {
            pthread_mutex_unlock(&ss->files_mutex);
            log_message(LOG_WARN, "File '%s' already exists", filename);
            return -1;
        }
    }
    
    if (ss->file_count >= MAX_FILES) {
    pthread_mutex_unlock(&ss->files_mutex);
        log_message(LOG_ERROR, "Maximum file limit reached");
        return -1;
    }
    
    FileData *file = &ss->files[ss->file_count];
    memset(file, 0, sizeof(FileData));
    
    safe_strncpy(file->filename, filename, sizeof(file->filename));
    safe_strncpy(file->owner, owner, sizeof(file->owner));
    file->created_time = time(NULL);
    file->modified_time = file->created_time;
    file->accessed_time = file->created_time;
    file->sentence_capacity = 10;
    file->sentences = calloc(file->sentence_capacity, sizeof(Sentence));
    
    // CRITICAL FIX: Initialize with 1 empty sentence so WRITE to sentence 0 works
    file->sentence_count = 1;
    file->sentences[0].word_count = 0;
    file->sentences[0].word_capacity = 10;
    file->sentences[0].words = calloc(10, sizeof(Word));
    file->sentences[0].delimiter = '\0';  // No delimiter yet
    init_sentence_mutex(&file->sentences[0]);  // Initialize sentence-level write lock
    
    pthread_rwlock_init(&file->file_rwlock, NULL);
    
    ss->file_count++;
    
    // Save empty file to disk
    save_file_to_disk(ss, file);
    
    pthread_mutex_unlock(&ss->files_mutex);
    
    log_message(LOG_INFO, "Created file '%s' for owner '%s'", filename, owner);
    return 0;
}

int delete_file(StorageServer *ss, const char *filename) {
    pthread_mutex_lock(&ss->files_mutex);
    
    int found = -1;
    for (int i = 0; i < ss->file_count; i++) {
        if (strcmp(ss->files[i].filename, filename) == 0) {
            found = i;
            break;
        }
    }
    
    if (found < 0) {
        pthread_mutex_unlock(&ss->files_mutex);
        return -1;
    }
    
    // Delete from disk
    char filepath[MAX_PATH];
    snprintf(filepath, sizeof(filepath), "%s/%s", ss->storage_path, filename);
    unlink(filepath);
    
    // ============ PERSISTENCE: Delete metadata file ============
    char metadata_path[MAX_PATH];
    get_metadata_path(ss, filename, metadata_path, sizeof(metadata_path));
    unlink(metadata_path);
    // ============ END PERSISTENCE ============
    
    // Free memory
    FileData *file = &ss->files[found];
    for (int i = 0; i < file->sentence_count; i++) {
        destroy_sentence_mutex(&file->sentences[i]);  // Destroy sentence mutexes
        free(file->sentences[i].words);
    }
    free(file->sentences);
    pthread_rwlock_destroy(&file->file_rwlock);
    
    // Remove from array
    for (int i = found; i < ss->file_count - 1; i++) {
        ss->files[i] = ss->files[i + 1];
    }
    ss->file_count--;
    
    pthread_mutex_unlock(&ss->files_mutex);
    
    log_message(LOG_INFO, "Deleted file '%s'", filename);
    return 0;
}

int read_file_content(StorageServer *ss, const char *filename, char *buffer, int buffer_size) {
    pthread_mutex_lock(&ss->files_mutex);
    
    log_message(LOG_DEBUG, "READ request for file '%s' (currently have %d files)", filename, ss->file_count);
    
    FileData *file = NULL;
    for (int i = 0; i < ss->file_count; i++) {
        log_message(LOG_DEBUG, "  Checking file[%d]: '%s'", i, ss->files[i].filename);
        if (strcmp(ss->files[i].filename, filename) == 0) {
            file = &ss->files[i];
            log_message(LOG_DEBUG, "  ✓ Found file '%s' at index %d", filename, i);
            break;
        }
    }
    
    if (!file) {
        log_message(LOG_WARN, "  ✗ File '%s' not found in storage", filename);
        pthread_mutex_unlock(&ss->files_mutex);
        return -1;
    }
    
    // Acquire read lock on the file (allows multiple concurrent readers)
    pthread_rwlock_rdlock(&file->file_rwlock);
    
    // Release global files_mutex - we only need the file-level lock for reading
    // This allows other operations on other files to proceed concurrently
    pthread_mutex_unlock(&ss->files_mutex);
    
    // Update accessed time
    file->accessed_time = time(NULL);
    
    // ============ PERSISTENCE: Save updated metadata ============
    save_file_metadata(ss, file);
    // ============ END PERSISTENCE ============
    
    int result = serialize_sentences_to_text(file, buffer, buffer_size);
    log_message(LOG_DEBUG, "Serialized file '%s': %d bytes", filename, (int)strlen(buffer));
    
    // Release file read lock
    pthread_rwlock_unlock(&file->file_rwlock);
    return result;
}



int load_file_from_disk(StorageServer *ss, const char *filename) {
    char filepath[MAX_PATH];
    snprintf(filepath, sizeof(filepath), "%s/%s", ss->storage_path, filename);
    
    FILE *fp = fopen(filepath, "r");
    if (!fp) {
        return -1;
    }
    
    fseek(fp, 0, SEEK_END);
    long size = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    
    char *content = malloc(size + 1);
    fread(content, 1, size, fp);
    content[size] = '\0';
    fclose(fp);
    
    // Find or create file entry
    FileData *file = NULL;
    for (int i = 0; i < ss->file_count; i++) {
        if (strcmp(ss->files[i].filename, filename) == 0) {
            file = &ss->files[i];
            break;
        }
    }
    
    if (file) {
        parse_file_to_sentences(file, content);
    }
    
    free(content);
    return 0;
}

int save_file_to_disk(StorageServer *ss, FileData *file) {
    char filepath[MAX_PATH];
    snprintf(filepath, sizeof(filepath), "%s/%s", ss->storage_path, file->filename);
    
    FILE *fp = fopen(filepath, "w");
    if (!fp) {
        log_message(LOG_ERROR, "Failed to open file for writing: %s", filepath);
        return -1;
    }
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_sentences_to_text(file, buffer, sizeof(buffer));
    fprintf(fp, "%s", buffer);
    
    fclose(fp);
    
    // ============ PERSISTENCE: Save metadata alongside file ============
    save_file_metadata(ss, file);
    // ============ END PERSISTENCE ============
    
    log_message(LOG_DEBUG, "Saved file '%s' to disk", file->filename);
    return 0;
}

// ==================== 'S PART: Sentence Parsing ====================

int parse_file_to_sentences(FileData *file, const char *content) {
    // Free existing sentences
    for (int i = 0; i < file->sentence_count; i++) {
        destroy_sentence_mutex(&file->sentences[i]);  // Destroy mutexes before freeing
        free(file->sentences[i].words);
    }
    file->sentence_count = 0;
    
    if (!content || strlen(content) == 0) {
        return 0;
    }
    
    const char *ptr = content;
    char word_buffer[WORD_SIZE];
    int word_idx = 0;
    
    Sentence current_sentence;
    current_sentence.word_capacity = 10;
    current_sentence.words = calloc(current_sentence.word_capacity, sizeof(Word));
    current_sentence.word_count = 0;
    current_sentence.delimiter = '\0';
    init_sentence_mutex(&current_sentence);  // Initialize mutex for current sentence
    
    while (*ptr) {
        if (isspace(*ptr)) {
            if (word_idx > 0) {
                word_buffer[word_idx] = '\0';
                if (current_sentence.word_count >= current_sentence.word_capacity) {
                    current_sentence.word_capacity *= 2;
                    current_sentence.words = realloc(current_sentence.words, 
                                                     current_sentence.word_capacity * sizeof(Word));
                }
                safe_strncpy(current_sentence.words[current_sentence.word_count].text, 
                           word_buffer, WORD_SIZE);
                current_sentence.word_count++;
                word_idx = 0;
            }
            ptr++;
        } else if (*ptr == '.' || *ptr == '!' || *ptr == '?') {
            if (word_idx > 0) {
                word_buffer[word_idx] = '\0';
                if (current_sentence.word_count >= current_sentence.word_capacity) {
                    current_sentence.word_capacity *= 2;
                    current_sentence.words = realloc(current_sentence.words, 
                                                     current_sentence.word_capacity * sizeof(Word));
                }
                safe_strncpy(current_sentence.words[current_sentence.word_count].text, 
                           word_buffer, WORD_SIZE);
                current_sentence.word_count++;
                word_idx = 0;
            }
            
            current_sentence.delimiter = *ptr;
            
            if (file->sentence_count >= file->sentence_capacity) {
                file->sentence_capacity *= 2;
                file->sentences = realloc(file->sentences, 
                                        file->sentence_capacity * sizeof(Sentence));
            }
            file->sentences[file->sentence_count++] = current_sentence;
            
            current_sentence.word_capacity = 10;
            current_sentence.words = calloc(current_sentence.word_capacity, sizeof(Word));
            current_sentence.word_count = 0;
            current_sentence.delimiter = '\0';
            init_sentence_mutex(&current_sentence);  // Initialize mutex for new sentence
            
            ptr++;
        } else {
            if ((size_t)word_idx < sizeof(word_buffer) - 1) {
                word_buffer[word_idx++] = *ptr;
            }
            ptr++;
        }
    }
    
    if (word_idx > 0 || current_sentence.word_count > 0) {
        if (word_idx > 0) {
            word_buffer[word_idx] = '\0';
            if (current_sentence.word_count >= current_sentence.word_capacity) {
                current_sentence.word_capacity *= 2;
                current_sentence.words = realloc(current_sentence.words, 
                                                current_sentence.word_capacity * sizeof(Word));
            }
            safe_strncpy(current_sentence.words[current_sentence.word_count].text, 
                       word_buffer, WORD_SIZE);
            current_sentence.word_count++;
        }
        
        if (file->sentence_count >= file->sentence_capacity) {
            file->sentence_capacity *= 2;
            file->sentences = realloc(file->sentences, 
                                    file->sentence_capacity * sizeof(Sentence));
        }
        file->sentences[file->sentence_count++] = current_sentence;
    } else {
        free(current_sentence.words);
    }
    
    return 0;
}

int serialize_sentences_to_text(FileData *file, char *buffer, int buffer_size) {
    char *ptr = buffer;
    int remaining = buffer_size;
    
    for (int i = 0; i < file->sentence_count && remaining > 0; i++) {
        Sentence *sent = &file->sentences[i];
        for (int j = 0; j < sent->word_count && remaining > 0; j++) {
            // Write the word
            int word_len = strlen(sent->words[j].text);
            if (word_len < remaining) {
                memcpy(ptr, sent->words[j].text, word_len);
                ptr += word_len;
                remaining -= word_len;
            }
            
            // Add trailing spaces (if not the last word, or if explicitly set)
            if (j < sent->word_count - 1 && remaining > 0) {
                int spaces = sent->words[j].trailing_spaces > 0 ? sent->words[j].trailing_spaces : 1;
                for (int s = 0; s < spaces && remaining > 0; s++) {
                    *ptr++ = ' ';
                    remaining--;
                }
            }
        }
        
        if (sent->delimiter != '\0' && remaining > 0) {
            *ptr++ = sent->delimiter;
            remaining--;
        }
        
        // Only add space before next sentence if next sentence has words
        if (i < file->sentence_count - 1 && remaining > 0) {
            // Check if next sentence has words
            if (file->sentences[i + 1].word_count > 0) {
                *ptr++ = ' ';
                remaining--;
            }
        }
    }
    
    if (remaining > 0) {
        *ptr = '\0';
    }
    
    return 0;
}

// ============ TEJASVINI'S PART: Write Operations ============

int write_to_sentence(StorageServer *ss, const char *filename, int sentence_index,
                     int word_index, const char *words[], int word_count) {
    pthread_mutex_lock(&ss->files_mutex);
    
    log_message(LOG_DEBUG, "SS %s: WRITE request for file '%s' (sentence %d, word %d, count %d)", 
               ss->ss_id, filename, sentence_index, word_index, word_count);
    
    FileData *file = NULL;
    for (int i = 0; i < ss->file_count; i++) {
        log_message(LOG_DEBUG, "  Checking file[%d]: '%s' vs '%s'", i, ss->files[i].filename, filename);
        if (strcmp(ss->files[i].filename, filename) == 0) {
            file = &ss->files[i];
            log_message(LOG_DEBUG, "  ✓ Found file '%s' for WRITE", filename);
            break;
        }
    }
    
    if (!file) {
        pthread_mutex_unlock(&ss->files_mutex);
        log_message(LOG_ERROR, "File '%s' not found for WRITE (SS %s has %d files)", 
                   filename, ss->ss_id, ss->file_count);
        return -1;
    }
    
    // Check if sentence index is valid (must be <= sentence_count for appending)
    // Note: sentence_index can equal sentence_count ONLY if previous sentence has delimiter
    if (sentence_index < 0 || sentence_index > file->sentence_count) {
        pthread_mutex_unlock(&ss->files_mutex);
        log_message(LOG_ERROR, "Sentence index %d out of range (valid: 0-%d)", sentence_index, file->sentence_count);
        return -1;
    }
    
    // If trying to write to a new sentence (sentence_index == sentence_count)
    if (sentence_index == file->sentence_count) {
        // Check if previous sentence has a delimiter
        if (file->sentence_count > 0 && file->sentences[file->sentence_count - 1].delimiter == '\0') {
            pthread_mutex_unlock(&ss->files_mutex);
            log_message(LOG_ERROR, "Cannot create new sentence: previous sentence lacks delimiter");
            return -2;  // Special error code for missing delimiter
        }
        
        // Auto-expand sentences array if needed
        if (sentence_index >= file->sentence_capacity) {
            int new_capacity = sentence_index + 10;
            file->sentences = realloc(file->sentences, new_capacity * sizeof(Sentence));
            for (int i = file->sentence_capacity; i < new_capacity; i++) {
                memset(&file->sentences[i], 0, sizeof(Sentence));
                file->sentences[i].word_capacity = 10;
                file->sentences[i].words = calloc(10, sizeof(Word));
                init_sentence_mutex(&file->sentences[i]);  // Initialize sentence mutex
            }
            file->sentence_capacity = new_capacity;
        }
        
        // Initialize new sentence WITHOUT default delimiter
        file->sentences[sentence_index].word_count = 0;
        file->sentences[sentence_index].delimiter = '\0';  // No delimiter by default
        if (file->sentences[sentence_index].words == NULL) {
            file->sentences[sentence_index].word_capacity = 10;
            file->sentences[sentence_index].words = calloc(10, sizeof(Word));
            init_sentence_mutex(&file->sentences[sentence_index]);  // Initialize sentence mutex
        }
        file->sentence_count = sentence_index + 1;
        log_message(LOG_DEBUG, "Created new sentence %d for file '%s'", sentence_index, filename);
    }
    
    pthread_rwlock_wrlock(&file->file_rwlock);
    
    // Release global files_mutex - we only need the file-level write lock
    pthread_mutex_unlock(&ss->files_mutex);
    
    Sentence *sent = &file->sentences[sentence_index];
    
    // Validate word_index (must be 0 to word_count for valid insertion/append)
    if (word_index < 0 || word_index > sent->word_count + 1) {
        pthread_rwlock_unlock(&file->file_rwlock);
        log_message(LOG_ERROR, "Word index %d out of range (valid: 0-%d)", word_index, sent->word_count + 1);
        return -1;
    }
    
    // Calculate new word count after insertion
    int new_count = sent->word_count + word_count;
    
    // Ensure capacity
    if (new_count > sent->word_capacity) {
        sent->word_capacity = new_count + 10;
        sent->words = realloc(sent->words, sent->word_capacity * sizeof(Word));
    }
    
    // SHIFT existing words to make room for insertion (not replacement!)
    if (word_index < sent->word_count) {
        memmove(&sent->words[word_index + word_count], 
                &sent->words[word_index],
                (sent->word_count - word_index) * sizeof(Word));
    }
    
    // Insert new words at word_index
    for (int i = 0; i < word_count; i++) {
        // Just copy the word as-is (delimiters are handled separately by caller)
        safe_strncpy(sent->words[word_index + i].text, words[i], WORD_SIZE);
    }
    
    sent->word_count = new_count;
    file->modified_time = time(NULL);
    
    // ============ PERSISTENCE: Save updated metadata ============
    save_file_metadata(ss, file);
    // ============ END PERSISTENCE ============
    
    pthread_rwlock_unlock(&file->file_rwlock);
    
    log_message(LOG_INFO, "Wrote %d words to sentence %d in file '%s'", 
               word_count, sentence_index, filename);
    return 0;
}

// Helper function to move words from a sentence to the next sentence
// IMPORTANT: Caller must hold appropriate locks (files_mutex or file write lock)
// Used when a delimiter is inserted in the middle of a sentence
int move_words_to_next_sentence(StorageServer *ss, const char *filename, int sentence_index, int from_word_index) {
    // Find file (caller should have already done this, but we need to re-find)
    FileData *file = NULL;
    for (int i = 0; i < ss->file_count; i++) {
        if (strcmp(ss->files[i].filename, filename) == 0) {
            file = &ss->files[i];
            break;
        }
    }
    
    if (!file || sentence_index < 0 || sentence_index >= file->sentence_count) {
        return -1;
    }
    
    Sentence *current_sent = &file->sentences[sentence_index];
    
    // Determine if we should work with shadow buffer or live data
    Word *source_words;
    int source_word_count;
    
    if (current_sent->shadow_words != NULL) {
        // Use shadow buffer (there's an uncommitted write in progress)
        source_words = current_sent->shadow_words;
        source_word_count = current_sent->shadow_word_count;
    } else {
        // Use live data
        source_words = current_sent->words;
        source_word_count = current_sent->word_count;
    }
    
    // Check if there are words to move
    if (from_word_index >= source_word_count) {
        // No words to move
        return 0;
    }
    
    int words_to_move = source_word_count - from_word_index;
    
    // Create or access the next sentence
    int next_sentence_index = sentence_index + 1;
    
    // Ensure next sentence exists
    if (next_sentence_index >= file->sentence_count) {
        // Need to create next sentence
        if (file->sentence_count >= file->sentence_capacity) {
            int new_capacity = file->sentence_count + 10;
            file->sentences = realloc(file->sentences, new_capacity * sizeof(Sentence));
            for (int i = file->sentence_capacity; i < new_capacity; i++) {
                memset(&file->sentences[i], 0, sizeof(Sentence));
                file->sentences[i].word_capacity = 10;
                file->sentences[i].words = calloc(10, sizeof(Word));
                init_sentence_mutex(&file->sentences[i]);  // Initialize sentence mutex
            }
            file->sentence_capacity = new_capacity;
        }
        
        file->sentences[next_sentence_index].word_count = 0;
        file->sentences[next_sentence_index].delimiter = '\0';
        if (file->sentences[next_sentence_index].words == NULL) {
            file->sentences[next_sentence_index].word_capacity = 10;
            file->sentences[next_sentence_index].words = calloc(10, sizeof(Word));
            init_sentence_mutex(&file->sentences[next_sentence_index]);  // Initialize sentence mutex
        }
        file->sentence_count = next_sentence_index + 1;
    }
    
    Sentence *next_sent = &file->sentences[next_sentence_index];
    
    // Ensure next sentence has enough capacity
    int new_count = next_sent->word_count + words_to_move;
    if (new_count > next_sent->word_capacity) {
        next_sent->word_capacity = new_count + 10;
        next_sent->words = realloc(next_sent->words, next_sent->word_capacity * sizeof(Word));
    }
    
    // Move existing words in next sentence to make room at the beginning
    if (next_sent->word_count > 0) {
        memmove(&next_sent->words[words_to_move], 
                &next_sent->words[0],
                next_sent->word_count * sizeof(Word));
    }
    
    // Copy words from current sentence to next sentence
    memcpy(&next_sent->words[0],
           &source_words[from_word_index],
           words_to_move * sizeof(Word));
    
    next_sent->word_count = new_count;
    
    // IMPORTANT: Move the delimiter from current sentence to next sentence
    // The delimiter belongs to the sentence, so if we're splitting the sentence,
    // the delimiter should move with the words being moved
    if (current_sent->shadow_words != NULL) {
        // Working with shadow buffer
        char old_delimiter = current_sent->shadow_delimiter;
        current_sent->shadow_delimiter = '\0';  // Current sentence loses its delimiter
        // If next sentence already has a delimiter, preserve the current one
        // Otherwise, transfer the delimiter
        if (next_sent->delimiter == '\0') {
            next_sent->delimiter = old_delimiter;
        }
    } else {
        // Working with live data
        char old_delimiter = current_sent->delimiter;
        current_sent->delimiter = '\0';  // Current sentence loses its delimiter  
        // If next sentence already has a delimiter, preserve the current one
        // Otherwise, transfer the delimiter
        if (next_sent->delimiter == '\0') {
            next_sent->delimiter = old_delimiter;
        }
    }
    
    // Update the source (shadow or live)
    if (current_sent->shadow_words != NULL) {
        // Update shadow buffer
        current_sent->shadow_word_count = from_word_index;
    } else {
        // Update live data
        current_sent->word_count = from_word_index;
    }
    
    log_message(LOG_DEBUG, "Moved %d words from sentence %d to sentence %d (delimiter also moved)", 
               words_to_move, sentence_index, next_sentence_index);
    
    return 0;
}

// New function to write words with spacing information
// Uses shadow buffers to isolate uncommitted writes from readers
int write_to_sentence_with_spaces(StorageServer *ss, const char *filename, int sentence_index,
                     int word_index, WordWithSpaces *words, int word_count, int client_socket) {
    log_message(LOG_DEBUG, "[CLIENT fd=%d] WRITE request: file='%s', sentence=%d, word=%d, count=%d",
                client_socket, filename, sentence_index, word_index, word_count);
    
    pthread_mutex_lock(&ss->files_mutex);
    
    FileData *file = NULL;
    for (int i = 0; i < ss->file_count; i++) {
        if (strcmp(ss->files[i].filename, filename) == 0) {
            file = &ss->files[i];
            break;
        }
    }
    
    if (!file) {
        pthread_mutex_unlock(&ss->files_mutex);
        return -1;
    }
    
    if (sentence_index < 0 || sentence_index > file->sentence_count) {
        pthread_mutex_unlock(&ss->files_mutex);
        return -1;
    }
    
    // If trying to write to a new sentence
    if (sentence_index == file->sentence_count) {
        if (file->sentence_count > 0 && file->sentences[file->sentence_count - 1].delimiter == '\0') {
            pthread_mutex_unlock(&ss->files_mutex);
            return -2;
        }
        
        if (sentence_index >= file->sentence_capacity) {
            int new_capacity = sentence_index + 10;
            file->sentences = realloc(file->sentences, new_capacity * sizeof(Sentence));
            for (int i = file->sentence_capacity; i < new_capacity; i++) {
                memset(&file->sentences[i], 0, sizeof(Sentence));
                file->sentences[i].word_capacity = 10;
                file->sentences[i].words = calloc(10, sizeof(Word));
                init_sentence_mutex(&file->sentences[i]);  // Initialize sentence mutex
            }
            file->sentence_capacity = new_capacity;
        }
        
        file->sentences[sentence_index].word_count = 0;
        file->sentences[sentence_index].delimiter = '\0';
        if (file->sentences[sentence_index].words == NULL) {
            file->sentences[sentence_index].word_capacity = 10;
            file->sentences[sentence_index].words = calloc(10, sizeof(Word));
            init_sentence_mutex(&file->sentences[sentence_index]);  // Initialize sentence mutex
        }
        file->sentence_count = sentence_index + 1;
    }
    
    Sentence *sent = &file->sentences[sentence_index];
    
    // CRITICAL: Check if sentence is locked by another client BEFORE trying to acquire mutex
    // We check this while still holding files_mutex to ensure atomicity
    if (sent->locked_by_client != -1 && sent->locked_by_client != client_socket) {
        // Another client holds the write lock on this sentence
        pthread_mutex_unlock(&ss->files_mutex);
        log_message(LOG_WARN, "[CLIENT fd=%d] LOCK DENIED: Sentence %d of file '%s' is already locked by client fd=%d", 
                   client_socket, sentence_index, filename, sent->locked_by_client);
        return -3;  // Sentence locked by another client
    }
    
    // Try to acquire sentence-level mutex briefly to modify the shadow buffer
    pthread_mutex_lock(&sent->sentence_mutex);
    
    // Mark this sentence as locked by this client (if not already locked by same client)
    if (sent->locked_by_client == -1) {
        sent->locked_by_client = client_socket;
        log_message(LOG_INFO, "[CLIENT fd=%d] LOCK ACQUIRED: Sentence %d of file '%s' (lock will be held until ETIRW)", 
                    client_socket, sentence_index, filename);
    } else {
        log_message(LOG_DEBUG, "[CLIENT fd=%d] LOCK REUSED: Already holding lock on sentence %d of file '%s'", 
                    client_socket, sentence_index, filename);
    }
    
    // Create shadow buffer if this is the first write to this sentence by this client
    if (sent->shadow_words == NULL) {
        // Copy current live data to shadow buffer
        sent->shadow_word_capacity = sent->word_capacity;
        sent->shadow_word_count = sent->word_count;
        sent->shadow_words = calloc(sent->shadow_word_capacity, sizeof(Word));
        sent->shadow_delimiter = sent->delimiter;
        
        for (int i = 0; i < sent->word_count; i++) {
            safe_strncpy(sent->shadow_words[i].text, sent->words[i].text, WORD_SIZE);
            sent->shadow_words[i].trailing_spaces = sent->words[i].trailing_spaces;
        }
        
        log_message(LOG_INFO, "[CLIENT fd=%d] SHADOW BUFFER created for sentence %d of file '%s' (copied %d words from live data)", 
                    client_socket, sentence_index, filename, sent->word_count);
    }
    
    // Release global files_mutex - we hold sentence mutex now
    pthread_mutex_unlock(&ss->files_mutex);
    
    // Apply changes to SHADOW BUFFER (not live data)
    // Allow inserting at the end (word_index == shadow_word_count) but not beyond
    if (word_index < 0 || word_index > sent->shadow_word_count) {
        pthread_mutex_unlock(&sent->sentence_mutex);
        return -1;
    }
    
    int new_count = sent->shadow_word_count + word_count;
    
    if (new_count > sent->shadow_word_capacity) {
        sent->shadow_word_capacity = new_count + 10;
        sent->shadow_words = realloc(sent->shadow_words, sent->shadow_word_capacity * sizeof(Word));
    }
    
    // Shift existing words in shadow buffer to make room
    if (word_index < sent->shadow_word_count) {
        memmove(&sent->shadow_words[word_index + word_count], 
                &sent->shadow_words[word_index],
                (sent->shadow_word_count - word_index) * sizeof(Word));
    }
    
    // Insert new words into shadow buffer (keep delimiters in text)
    for (int i = 0; i < word_count; i++) {
        safe_strncpy(sent->shadow_words[word_index + i].text, words[i].text, WORD_SIZE);
        sent->shadow_words[word_index + i].trailing_spaces = (words[i].trailing_spaces > 0) ? words[i].trailing_spaces : 1;
    }
    
    sent->shadow_word_count = new_count;
    
    // IMMEDIATE REPARSE: After inserting words, reparse shadow buffer by delimiters
    // This splits sentences immediately so next write sees the new structure
    // Build full text from shadow buffer
    char full_text[MAX_CONTENT * 10] = "";
    int pos = 0;
    for (int j = 0; j < sent->shadow_word_count; j++) {
        if (pos > 0) full_text[pos++] = ' ';
        int word_len = strlen(sent->shadow_words[j].text);
        memcpy(full_text + pos, sent->shadow_words[j].text, word_len);
        pos += word_len;
    }
    if (sent->shadow_delimiter != '\0') {
        full_text[pos++] = sent->shadow_delimiter;
    }
    full_text[pos] = '\0';
    
    // Now scan full_text for delimiters and split if found
    int has_delimiter = 0;
    for (int j = 0; j < pos; j++) {
        if (full_text[j] == '.' || full_text[j] == '!' || full_text[j] == '?') {
            has_delimiter = 1;
            break;
        }
    }
    
    pthread_mutex_unlock(&sent->sentence_mutex);
    
    if (has_delimiter) {
        // Need to reparse the entire file to split sentences
        // But we need files_mutex for this
        pthread_mutex_lock(&ss->files_mutex);
        
        // Commit this shadow buffer to live first
        pthread_mutex_lock(&sent->sentence_mutex);
        free(sent->words);
        sent->words = sent->shadow_words;
        sent->word_count = sent->shadow_word_count;
        sent->word_capacity = sent->shadow_word_capacity;
        sent->delimiter = sent->shadow_delimiter;
        sent->shadow_words = NULL;
        sent->shadow_word_count = 0;
        sent->shadow_word_capacity = 0;
        sent->shadow_delimiter = '\0';
        // Keep lock held: locked_by_client stays the same
        pthread_mutex_unlock(&sent->sentence_mutex);
        
        // Now reparse entire file
        reparse_file_sentences(file);
        
        // After reparse, re-acquire lock on sentence 0 (or wherever the data ended up)
        // The client's lock is preserved conceptually, but sentence structure changed
        if (sentence_index < file->sentence_count) {
            file->sentences[sentence_index].locked_by_client = client_socket;
        }
        
        pthread_mutex_unlock(&ss->files_mutex);
        
        log_message(LOG_INFO, "[CLIENT fd=%d] Immediate reparse after write: %d sentences now", 
                   client_socket, file->sentence_count);
    }
    
    log_message(LOG_INFO, "Wrote %d words to shadow buffer of sentence %d in file '%s' (client %d)", 
               word_count, sentence_index, filename, client_socket);
    return 0;
}

// IMPORTANT: Caller must hold appropriate locks
int set_sentence_delimiter(StorageServer *ss, const char *filename, int sentence_index, char delimiter) {
    // Find file (caller should have located it, but we need to re-find)
    FileData *file = NULL;
    for (int i = 0; i < ss->file_count; i++) {
        if (strcmp(ss->files[i].filename, filename) == 0) {
            file = &ss->files[i];
            break;
        }
    }
    
    if (!file || sentence_index < 0) {
        return -1;
    }
    
    // Create empty sentences if they don't exist yet (for consecutive delimiters like ...)
    while (sentence_index >= file->sentence_count) {
        if (file->sentence_count >= file->sentence_capacity) {
            file->sentence_capacity = (file->sentence_capacity == 0) ? 4 : file->sentence_capacity * 2;
            file->sentences = realloc(file->sentences, file->sentence_capacity * sizeof(Sentence));
        }
        
        Sentence empty_sentence;
        memset(&empty_sentence, 0, sizeof(empty_sentence));
        empty_sentence.word_capacity = 4;
        empty_sentence.words = malloc(empty_sentence.word_capacity * sizeof(Word));
        empty_sentence.word_count = 0;
        empty_sentence.delimiter = '\0';
        init_sentence_mutex(&empty_sentence);  // Initialize sentence mutex
        
        file->sentences[file->sentence_count++] = empty_sentence;
    }
    
    file->sentences[sentence_index].delimiter = delimiter;
    
    // If this sentence has an active shadow buffer, also update the shadow delimiter
    Sentence *sent = &file->sentences[sentence_index];
    if (sent->shadow_words != NULL) {
        sent->shadow_delimiter = delimiter;
    }
    
    file->modified_time = time(NULL);
    
    // ============ PERSISTENCE: Save updated metadata ============
    save_file_metadata(ss, file);
    // ============ END PERSISTENCE ============
    
    log_message(LOG_DEBUG, "Set delimiter '%c' on sentence %d of file '%s'", delimiter, sentence_index, filename);
    
    return 0;
}

// Reparse the entire file to split sentences based on delimiters (. ! ?)
// This is called after ETIRW to restructure the file based on actual delimiters in words
void reparse_file_sentences(FileData *file) {
    // First, collect all words from all sentences into one continuous text
    // IMPORTANT: Include existing delimiters too!
    char full_text[MAX_CONTENT * 100] = "";  // Large buffer
    int pos = 0;
    
    for (int i = 0; i < file->sentence_count; i++) {
        Sentence *sent = &file->sentences[i];
        for (int j = 0; j < sent->word_count; j++) {
            if (pos > 0) {
                full_text[pos++] = ' ';
            }
            int word_len = strlen(sent->words[j].text);
            memcpy(full_text + pos, sent->words[j].text, word_len);
            pos += word_len;
        }
        // Include the sentence delimiter if it exists
        if (sent->delimiter != '\0') {
            full_text[pos++] = sent->delimiter;
        }
    }
    full_text[pos] = '\0';
    
    log_message(LOG_DEBUG, "Reparsing file: full_text = '%s'", full_text);
    
    // Free all old sentences
    for (int i = 0; i < file->sentence_count; i++) {
        free(file->sentences[i].words);
    }
    free(file->sentences);
    
    // Now reparse from scratch using parse_file_to_sentences
    file->sentence_count = 0;
    file->sentence_capacity = 4;
    file->sentences = calloc(file->sentence_capacity, sizeof(Sentence));
    
    parse_file_to_sentences(file, full_text);
}

// Commit shadow buffers to live data and release sentence locks
int commit_write(StorageServer *ss, const char *filename, int client_socket) {
    log_message(LOG_INFO, "[CLIENT fd=%d] ETIRW COMMIT starting for file '%s'", client_socket, filename);
    
    pthread_mutex_lock(&ss->files_mutex);
    
    FileData *file = NULL;
    for (int i = 0; i < ss->file_count; i++) {
        if (strcmp(ss->files[i].filename, filename) == 0) {
            file = &ss->files[i];
            break;
        }
    }
    
    if (!file) {
        pthread_mutex_unlock(&ss->files_mutex);
        return -1;
    }
    
    pthread_mutex_unlock(&ss->files_mutex);
    
    int committed_count = 0;
    
    // Commit all shadow buffers to live data
    for (int i = 0; i < file->sentence_count; i++) {
        Sentence *sent = &file->sentences[i];
        
        if (sent->shadow_words != NULL && sent->locked_by_client == client_socket) {
            // This sentence has uncommitted changes from this client
            pthread_mutex_lock(&sent->sentence_mutex);
            
            log_message(LOG_INFO, "[CLIENT fd=%d] COMMITTING sentence %d: %d words (shadow → live)", 
                        client_socket, i, sent->shadow_word_count);
            
            // Free old live data
            free(sent->words);
            
            // Swap shadow -> live (atomic commit)
            sent->words = sent->shadow_words;
            sent->word_count = sent->shadow_word_count;
            sent->word_capacity = sent->shadow_word_capacity;
            sent->delimiter = sent->shadow_delimiter;
            
            // Clear shadow buffer
            sent->shadow_words = NULL;
            sent->shadow_word_count = 0;
            sent->shadow_word_capacity = 0;
            sent->shadow_delimiter = '\0';
            
            // Release sentence lock
            log_message(LOG_INFO, "[CLIENT fd=%d] LOCK RELEASED: Sentence %d of file '%s'", 
                        client_socket, i, filename);
            sent->locked_by_client = -1;
            
            pthread_mutex_unlock(&sent->sentence_mutex);
            
            committed_count++;
        }
    }
    
    // Only reparse if this client actually committed something
    // Reparsing destroys all sentence structures, so we must not do it if other clients hold locks
    if (committed_count > 0) {
        // Check if ANY other client holds locks on this file
        int other_locks = 0;
        for (int i = 0; i < file->sentence_count; i++) {
            if (file->sentences[i].locked_by_client != -1) {
                other_locks++;
                log_message(LOG_WARN, "[CLIENT fd=%d] Cannot reparse yet: sentence %d still locked by client fd=%d", 
                           client_socket, i, file->sentences[i].locked_by_client);
            }
        }
        
        if (other_locks == 0) {
            // Safe to reparse - no active locks
            log_message(LOG_DEBUG, "[CLIENT fd=%d] Reparsing file '%s' (no active locks)", client_socket, filename);
            reparse_file_sentences(file);
        } else {
            log_message(LOG_WARN, "[CLIENT fd=%d] Skipping reparse of '%s' - %d sentences still locked by other clients", 
                       client_socket, filename, other_locks);
        }
    }
    
    file->modified_time = time(NULL);
    
    // Save to disk
    int result = save_file_to_disk(ss, file);
    
    log_message(LOG_INFO, "[CLIENT fd=%d] ETIRW COMMIT completed for file '%s' (%d sentences committed, saved to disk: %s)", 
                client_socket, filename, committed_count, result == 0 ? "SUCCESS" : "FAILED");
    return result;
}

// Rollback uncommitted changes for a disconnected client
void rollback_uncommitted_changes(StorageServer *ss, int client_socket) {
    pthread_mutex_lock(&ss->files_mutex);
    
    log_message(LOG_INFO, "[CLIENT fd=%d] ROLLBACK starting: Discarding uncommitted changes due to disconnect", client_socket);
    
    int rollback_count = 0;
    
    // Iterate through all files
    for (int i = 0; i < ss->file_count; i++) {
        FileData *file = &ss->files[i];
        
        // Iterate through all sentences in this file
        for (int j = 0; j < file->sentence_count; j++) {
            Sentence *sent = &file->sentences[j];
            
            pthread_mutex_lock(&sent->sentence_mutex);
            
            // Check if this sentence was locked by the disconnected client
            if (sent->locked_by_client == client_socket) {
                // Discard shadow buffer
                if (sent->shadow_words) {
                    log_message(LOG_WARN, "[CLIENT fd=%d] ROLLBACK: Discarding %d uncommitted words from sentence %d in file '%s'", 
                                client_socket, sent->shadow_word_count, j, file->filename);
                    free(sent->shadow_words);
                    sent->shadow_words = NULL;
                }
                
                sent->shadow_word_count = 0;
                sent->shadow_word_capacity = 0;
                sent->shadow_delimiter = '\0';
                
                // Release the lock
                log_message(LOG_INFO, "[CLIENT fd=%d] LOCK RELEASED (rollback): Sentence %d of file '%s'", 
                            client_socket, j, file->filename);
                sent->locked_by_client = -1;
                
                rollback_count++;
            }
            
            pthread_mutex_unlock(&sent->sentence_mutex);
        }
    }
    
    pthread_mutex_unlock(&ss->files_mutex);
    
    log_message(LOG_INFO, "[CLIENT fd=%d] ROLLBACK complete: %d sentences rolled back", client_socket, rollback_count);
}

// ============ TEJASVINI'S PART: Undo Functionality ============

int create_backup(StorageServer *ss, const char *filename) {
    pthread_mutex_lock(&ss->backup_mutex);
    
    FileData *file = NULL;
    for (int i = 0; i < ss->file_count; i++) {
        if (strcmp(ss->files[i].filename, filename) == 0) {
            file = &ss->files[i];
            break;
        }
    }
    
    if (!file) {
        pthread_mutex_unlock(&ss->backup_mutex);
        return -1;
    }
    
    // Find or create backup slot
    FileBackup *backup = NULL;
    for (int i = 0; i < ss->backup_count; i++) {
        if (strcmp(ss->backups[i].filename, filename) == 0) {
            backup = &ss->backups[i];
            // ============ TEJASVINI'S PART: Free old backup before replacing ============
            // Free old backup data
            for (int j = 0; j < backup->sentence_count; j++) {
                free(backup->sentences[j].words);
            }
            free(backup->sentences);
            // ============ END TEJASVINI'S PART ============
            break;
        }
    }
    
    if (!backup) {
        if (ss->backup_count >= MAX_FILES) {
            pthread_mutex_unlock(&ss->backup_mutex);
            return -1;
        }
        backup = &ss->backups[ss->backup_count++];
        safe_strncpy(backup->filename, filename, sizeof(backup->filename));
    }
    
    // Copy sentences
    backup->sentence_count = file->sentence_count;
    backup->sentences = calloc(file->sentence_count, sizeof(Sentence));
    
    // ============ PERSISTENCE: Backup metadata ============
    safe_strncpy(backup->owner, file->owner, sizeof(backup->owner));
    backup->created_time = file->created_time;
    backup->modified_time = file->modified_time;
    backup->accessed_time = file->accessed_time;
    // ============ END PERSISTENCE ============
    
    for (int i = 0; i < file->sentence_count; i++) {
        Sentence *src = &file->sentences[i];
        Sentence *dst = &backup->sentences[i];
        
        dst->word_count = src->word_count;
        dst->word_capacity = src->word_count;
        dst->words = calloc(src->word_count, sizeof(Word));
        dst->delimiter = src->delimiter;
        
        for (int j = 0; j < src->word_count; j++) {
            safe_strncpy(dst->words[j].text, src->words[j].text, WORD_SIZE);
        }
    }
    
    backup->backup_time = time(NULL);
    
    pthread_mutex_unlock(&ss->backup_mutex);
    
    log_message(LOG_DEBUG, "Created backup for file '%s'", filename);
    return 0;
}

int undo_last_change(StorageServer *ss, const char *filename) {
    pthread_mutex_lock(&ss->backup_mutex);
    pthread_mutex_lock(&ss->files_mutex);
    
    FileBackup *backup = NULL;
    int backup_index = -1;
    for (int i = 0; i < ss->backup_count; i++) {
        if (strcmp(ss->backups[i].filename, filename) == 0) {
            backup = &ss->backups[i];
            backup_index = i;
            break;
        }
    }
    
    if (!backup) {
        pthread_mutex_unlock(&ss->files_mutex);
        pthread_mutex_unlock(&ss->backup_mutex);
        log_message(LOG_WARN, "No backup found for file '%s'", filename);
        return -1;
    }
    
    FileData *file = NULL;
    for (int i = 0; i < ss->file_count; i++) {
        if (strcmp(ss->files[i].filename, filename) == 0) {
            file = &ss->files[i];
            break;
        }
    }
    
    if (!file) {
        pthread_mutex_unlock(&ss->files_mutex);
        pthread_mutex_unlock(&ss->backup_mutex);
        return -1;
    }
    
    pthread_rwlock_wrlock(&file->file_rwlock);
    
    // Release global mutexes - we only need the file-level write lock
    pthread_mutex_unlock(&ss->files_mutex);
    pthread_mutex_unlock(&ss->backup_mutex);
    
    // Free current sentences
    for (int i = 0; i < file->sentence_count; i++) {
        destroy_sentence_mutex(&file->sentences[i]);  // Destroy mutexes
        free(file->sentences[i].words);
    }
    free(file->sentences);
    
    // Restore from backup
    file->sentence_count = backup->sentence_count;
    file->sentence_capacity = backup->sentence_count;
    file->sentences = calloc(backup->sentence_count, sizeof(Sentence));
    
    // ============ PERSISTENCE: Restore metadata from backup ============
    safe_strncpy(file->owner, backup->owner, sizeof(file->owner));
    file->created_time = backup->created_time;
    file->modified_time = backup->modified_time;
    file->accessed_time = backup->accessed_time;
    // ============ END PERSISTENCE ============
    
    for (int i = 0; i < backup->sentence_count; i++) {
        Sentence *src = &backup->sentences[i];
        Sentence *dst = &file->sentences[i];
        
        dst->word_count = src->word_count;
        dst->word_capacity = src->word_count;
        dst->words = calloc(src->word_count, sizeof(Word));
        dst->delimiter = src->delimiter;
        init_sentence_mutex(dst);  // Initialize mutex for restored sentence
        
        for (int j = 0; j < src->word_count; j++) {
            safe_strncpy(dst->words[j].text, src->words[j].text, WORD_SIZE);
        }
    }
    
    // Note: Don't update modified_time here - we're restoring the old state
    
    // Save to disk
    save_file_to_disk(ss, file);
    
    // ============ TEJASVINI'S FIX: Clear backup after successful undo ============
    // This allows the next WRITE to create a fresh backup
    // Free the backup data
    for (int j = 0; j < backup->sentence_count; j++) {
        free(backup->sentences[j].words);
    }
    free(backup->sentences);
    
    // Remove backup from array
    for (int i = backup_index; i < ss->backup_count - 1; i++) {
        ss->backups[i] = ss->backups[i + 1];
    }
    ss->backup_count--;
    log_message(LOG_DEBUG, "Cleared backup for file '%s' after undo", filename);
    // ============ END TEJASVINI'S FIX ============
    
    pthread_rwlock_unlock(&file->file_rwlock);
    
    log_message(LOG_INFO, "Undid last change to file '%s'", filename);
    return 0;
}

// ============ TEJASVINI'S PART: Wrapper for UNDO command ============
int undo_file_changes(StorageServer *ss, const char *filename) {
    return undo_last_change(ss, filename);
}
// ============ END TEJASVINI'S PART ============

// ============ TEJASVINI'S PART: Get File Info Implementation ============
int get_file_info(StorageServer *ss, const char *filename, char *response, int response_size) {
    pthread_mutex_lock(&ss->files_mutex);
    
    FileData *file = NULL;
    for (int i = 0; i < ss->file_count; i++) {
        if (strcmp(ss->files[i].filename, filename) == 0) {
            file = &ss->files[i];
            break;
        }
    }
    
    if (!file) {
        pthread_mutex_unlock(&ss->files_mutex);
        return -1;
    }
    
    // Acquire read lock (allows concurrent INFO requests)
    pthread_rwlock_rdlock(&file->file_rwlock);
    
    // Release global files_mutex
    pthread_mutex_unlock(&ss->files_mutex);
    
    // Calculate file statistics
    int total_words = 0;
    int total_chars = 0;
    
    for (int i = 0; i < file->sentence_count; i++) {
        total_words += file->sentences[i].word_count;
        for (int j = 0; j < file->sentences[i].word_count; j++) {
            total_chars += strlen(file->sentences[i].words[j].text);
        }
    }
    
    // Get file size
    char filepath[MAX_PATH];
    snprintf(filepath, sizeof(filepath), "%s/%s", ss->storage_path, filename);
    struct stat st;
    long file_size = 0;
    if (stat(filepath, &st) == 0) {
        file_size = st.st_size;
    }
    
    // Format timestamps
    char created_str[64], modified_str[64], accessed_str[64];
    struct tm *tm_info;
    
    tm_info = localtime(&file->created_time);
    strftime(created_str, sizeof(created_str), "%Y-%m-%d %H:%M", tm_info);
    
    tm_info = localtime(&file->modified_time);
    strftime(modified_str, sizeof(modified_str), "%Y-%m-%d %H:%M", tm_info);
    
    tm_info = localtime(&file->accessed_time);
    strftime(accessed_str, sizeof(accessed_str), "%Y-%m-%d %H:%M", tm_info);
    
    // Build response
    snprintf(response, response_size,
            "--> Created: %s\n"
            "--> Last Modified: %s\n"
            "--> Last Accessed: %s\n"
            "--> Size: %ld bytes\n"
            "--> Words: %d\n"
            "--> Characters: %d\n"
            "--> Sentences: %d\n",
            created_str, modified_str, accessed_str,
            file_size, total_words, total_chars, file->sentence_count);
    
    // Update accessed time
    file->accessed_time = time(NULL);
    
    // ============ PERSISTENCE: Save updated metadata ============
    save_file_metadata(ss, file);
    // ============ END PERSISTENCE ============
    
    pthread_rwlock_unlock(&file->file_rwlock);
    
    return 0;
}

// ============ FILE EXECUTION: Get File Content Implementation ============
int get_file_content(StorageServer *ss, const char *filename, char *response, int response_size) {
    pthread_mutex_lock(&ss->files_mutex);
    
    FileData *file = NULL;
    for (int i = 0; i < ss->file_count; i++) {
        if (strcmp(ss->files[i].filename, filename) == 0) {
            file = &ss->files[i];
            break;
        }
    }
    
    if (!file) {
        pthread_mutex_unlock(&ss->files_mutex);
        return -1;
    }
    
    // Acquire read lock (allows concurrent readers)
    pthread_rwlock_rdlock(&file->file_rwlock);
    
    // Release global files_mutex
    pthread_mutex_unlock(&ss->files_mutex);
    
    // Build the complete file content by concatenating all sentences and words
    char *content_ptr = response;
    int remaining = response_size - 1; // Reserve space for null terminator
    int total_written = 0;
    
    for (int i = 0; i < file->sentence_count && remaining > 0; i++) {
        Sentence *sentence = &file->sentences[i];
        
        // Add words in the sentence
        for (int j = 0; j < sentence->word_count && remaining > 0; j++) {
            Word *word = &sentence->words[j];
            int word_len = strlen(word->text);
            
            if (word_len + 1 < remaining) { // +1 for space
                strcpy(content_ptr, word->text);
                content_ptr += word_len;
                remaining -= word_len;
                total_written += word_len;
                
                // Add space after word (except for last word in sentence)
                if (j < sentence->word_count - 1) {
                    *content_ptr++ = ' ';
                    remaining--;
                    total_written++;
                }
            } else {
                break; // Not enough space remaining
            }
        }
        
        // Add newline after sentence (except for last sentence)
        if (i < file->sentence_count - 1 && remaining > 0) {
            *content_ptr++ = '\n';
            remaining--;
            total_written++;
        }
    }
    
    // Null terminate
    *content_ptr = '\0';
    
    // Update accessed time
    file->accessed_time = time(NULL);
    save_file_metadata(ss, file);
    
    pthread_rwlock_unlock(&file->file_rwlock);
    
    log_message(LOG_DEBUG, "File content retrieved: %d characters", total_written);
    return 0;
}
// ============ END FILE EXECUTION ============

// ============ END TEJASVINI'S PART ============

// ============ PERSISTENCE: Metadata and File Loading Implementation ============

int ensure_metadata_directory(StorageServer *ss) {
    char metadata_dir[MAX_PATH];
    snprintf(metadata_dir, sizeof(metadata_dir), "%s/.metadata", ss->storage_path);
    return ensure_directory_exists(metadata_dir);
}

char* get_metadata_path(StorageServer *ss, const char *filename, char *path, size_t path_size) {
    snprintf(path, path_size, "%s/.metadata/%s.meta", ss->storage_path, filename);
    return path;
}

int save_file_metadata(StorageServer *ss, FileData *file) {
    char metadata_path[MAX_PATH];
    get_metadata_path(ss, file->filename, metadata_path, sizeof(metadata_path));
    
    FILE *fp = fopen(metadata_path, "w");
    if (!fp) {
        log_message(LOG_ERROR, "Failed to save metadata for file '%s': %s", 
                   file->filename, strerror(errno));
        return -1;
    }
    
    fprintf(fp, "filename=%s\n", file->filename);
    fprintf(fp, "owner=%s\n", file->owner);
    fprintf(fp, "created_time=%ld\n", file->created_time);
    fprintf(fp, "modified_time=%ld\n", file->modified_time);
    fprintf(fp, "accessed_time=%ld\n", file->accessed_time);
    fprintf(fp, "permissions=644\n");  // Default permissions for future use
    
    fclose(fp);
    log_message(LOG_DEBUG, "Saved metadata for file '%s'", file->filename);
    return 0;
}

int load_file_metadata(StorageServer *ss, const char *filename, SSFileMetadata *metadata) {
    char metadata_path[MAX_PATH];
    get_metadata_path(ss, filename, metadata_path, sizeof(metadata_path));
    
    FILE *fp = fopen(metadata_path, "r");
    if (!fp) {
        log_message(LOG_DEBUG, "No metadata file found for '%s', using defaults", filename);
        return -1;
    }
    
    char line[512];
    memset(metadata, 0, sizeof(SSFileMetadata));
    safe_strncpy(metadata->filename, filename, sizeof(metadata->filename));
    
    while (fgets(line, sizeof(line), fp)) {
        char key[256], value[256];
        if (sscanf(line, "%255[^=]=%255s", key, value) == 2) {
            if (strcmp(key, "owner") == 0) {
                safe_strncpy(metadata->owner, value, sizeof(metadata->owner));
            } else if (strcmp(key, "created_time") == 0) {
                metadata->created_time = atol(value);
            } else if (strcmp(key, "modified_time") == 0) {
                metadata->modified_time = atol(value);
            } else if (strcmp(key, "accessed_time") == 0) {
                metadata->accessed_time = atol(value);
            } else if (strcmp(key, "permissions") == 0) {
                metadata->permissions = atoi(value);
            }
        }
    }
    
    fclose(fp);
    log_message(LOG_DEBUG, "Loaded metadata for file '%s'", filename);
    return 0;
}

int scan_and_load_existing_files(StorageServer *ss) {
    DIR *dir = opendir(ss->storage_path);
    if (!dir) {
        log_message(LOG_ERROR, "Failed to open storage directory: %s", ss->storage_path);
        return -1;
    }
    
    struct dirent *entry;
    int loaded_count = 0;
    
    while ((entry = readdir(dir)) != NULL) {
        // Skip hidden files and metadata directory
        if (entry->d_name[0] == '.') {
            continue;
        }
        
        // Skip log files and other system files
        if (strstr(entry->d_name, "_logs.txt") || 
            strstr(entry->d_name, ".meta") ||
            strstr(entry->d_name, ".tmp")) {
            continue;
        }
        
        char filepath[MAX_PATH];
        snprintf(filepath, sizeof(filepath), "%s/%s", ss->storage_path, entry->d_name);
        
        // Verify it's a regular file (not a directory)
        struct stat file_stat;
        if (stat(filepath, &file_stat) != 0 || !S_ISREG(file_stat.st_mode)) {
            continue;
        }
        
        log_message(LOG_INFO, "Loading existing file: %s", entry->d_name);
        
        // Create file entry
        if (ss->file_count >= MAX_FILES) {
            log_message(LOG_WARN, "Maximum file limit reached, skipping file: %s", entry->d_name);
            break;
        }
        
        FileData *file = &ss->files[ss->file_count];
        memset(file, 0, sizeof(FileData));
        
        safe_strncpy(file->filename, entry->d_name, sizeof(file->filename));
        
        // Load metadata if available
        SSFileMetadata metadata;
        if (load_file_metadata(ss, entry->d_name, &metadata) == 0) {
            safe_strncpy(file->owner, metadata.owner, sizeof(file->owner));
            file->created_time = metadata.created_time;
            file->modified_time = metadata.modified_time;
            file->accessed_time = metadata.accessed_time;
        } else {
            // Use file system timestamps as fallback
            safe_strncpy(file->owner, "unknown", sizeof(file->owner));
            file->created_time = file_stat.st_ctime;
            file->modified_time = file_stat.st_mtime;
            file->accessed_time = file_stat.st_atime;
        }
        
        // Initialize sentence storage
        file->sentence_capacity = 10;
        file->sentences = calloc(file->sentence_capacity, sizeof(Sentence));
        file->sentence_count = 0;
        
        pthread_rwlock_init(&file->file_rwlock, NULL);
        
        // Load file content and parse into sentences
        FILE *fp = fopen(filepath, "r");
        if (fp) {
            fseek(fp, 0, SEEK_END);
            long size = ftell(fp);
            fseek(fp, 0, SEEK_SET);
            
            if (size > 0) {
                char *content = malloc(size + 1);
                if (content) {
                    fread(content, 1, size, fp);
                    content[size] = '\0';
                    
                    parse_file_to_sentences(file, content);
                    free(content);
                }
            } else {
                // Empty file - initialize with 1 empty sentence so WRITE works
                file->sentence_count = 1;
                file->sentences[0].word_count = 0;
                file->sentences[0].word_capacity = 10;
                file->sentences[0].words = calloc(10, sizeof(Word));
                file->sentences[0].delimiter = '\0';
                init_sentence_mutex(&file->sentences[0]);  // Initialize sentence mutex
                log_message(LOG_DEBUG, "Empty file '%s' initialized with 1 empty sentence", file->filename);
            }
            fclose(fp);
        } else {
            // Failed to open file - initialize with 1 empty sentence
            file->sentence_count = 1;
            file->sentences[0].word_count = 0;
            file->sentences[0].word_capacity = 10;
            file->sentences[0].words = calloc(10, sizeof(Word));
            file->sentences[0].delimiter = '\0';
            init_sentence_mutex(&file->sentences[0]);  // Initialize sentence mutex
            log_message(LOG_DEBUG, "Could not open file '%s', initialized with 1 empty sentence", file->filename);
        }
        
        ss->file_count++;
        loaded_count++;
        
        log_message(LOG_INFO, "Loaded file '%s' with %d sentences (owner: %s)", 
                   file->filename, file->sentence_count, file->owner);
    }
    
    closedir(dir);
    
    log_message(LOG_INFO, "Loaded %d existing files from storage", loaded_count);
    return loaded_count;
}

int load_all_files_on_startup(StorageServer *ss) {
    log_message(LOG_INFO, "Scanning storage directory for existing files...");
    return scan_and_load_existing_files(ss);
}

// ============ END PERSISTENCE ============

void cleanup_storage_server(StorageServer *ss) {
    ss->running = 0;
    
    close(ss->nm_socket);
    close(ss->client_socket);
    
    for (int i = 0; i < ss->file_count; i++) {
        FileData *file = &ss->files[i];
        for (int j = 0; j < file->sentence_count; j++) {
            free(file->sentences[j].words);
        }
        free(file->sentences);
    pthread_rwlock_destroy(&file->file_rwlock);
    }
    
    for (int i = 0; i < ss->backup_count; i++) {
        for (int j = 0; j < ss->backups[i].sentence_count; j++) {
            free(ss->backups[i].sentences[j].words);
        }
        free(ss->backups[i].sentences);
    }
    
    pthread_mutex_destroy(&ss->files_mutex);
    pthread_mutex_destroy(&ss->backup_mutex);
    
    log_message(LOG_INFO, "Storage Server shut down");
}
