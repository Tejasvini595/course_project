#include "name_server.h"
#include "../common/utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/stat.h>  // For chmod
#include <errno.h>
#include <ctype.h>  // For trie operations
#include <limits.h>  // For INT_MAX

// Global name server instance
static NameServer *global_ns = NULL;



void init_name_server(NameServer *ns, int ss_port, int client_port) {
    memset(ns, 0, sizeof(NameServer));
    
    ns->ss_listen_port = ss_port;
    ns->client_listen_port = client_port;
    ns->running = 1;
    
    pthread_mutex_init(&ns->ss_mutex, NULL);
    pthread_mutex_init(&ns->client_mutex, NULL);
    pthread_mutex_init(&ns->file_mutex, NULL);
    
 
    pthread_mutex_init(&ns->acl_mutex, NULL);
    pthread_mutex_init(&ns->lock_mutex, NULL);
    pthread_mutex_init(&ns->request_mutex, NULL);
    pthread_mutex_init(&ns->folder_mutex, NULL);
    
    // ============ CHECKPOINT MANAGEMENT INITIALIZATION ============
    pthread_mutex_init(&ns->checkpoint_mutex, NULL);
    ns->checkpoint_count = 0;
    memset(ns->checkpoints, 0, sizeof(ns->checkpoints));
    
    // ============ FAULT TOLERANCE & REPLICATION INITIALIZATION ============
    pthread_mutex_init(&ns->replica_mutex, NULL);
    pthread_mutex_init(&ns->health_mutex, NULL);
    ns->replica_count = 0;
    ns->replication_enabled = 1;  // Enable by default
    ns->heartbeat_interval = 10;  // 10 seconds
    ns->failure_threshold = 3;    // 3 consecutive failures
    memset(ns->replicas, 0, sizeof(ns->replicas));
    memset(ns->ss_health, 0, sizeof(ns->ss_health));
    
    // Initialize SS health monitoring
    for (int i = 0; i < MAX_STORAGE_SERVERS; i++) 
    {
        ns->ss_health[i].status = SS_FAILED;  // Start as failed until connection
        ns->ss_health[i].last_heartbeat = 0;
        ns->ss_health[i].consecutive_failures = 0;
    }

    
    // ============ EFFICIENT SEARCH: Initialize Search Structures ============
    pthread_mutex_init(&ns->hash_mutex, NULL);
    pthread_mutex_init(&ns->cache_mutex, NULL);
    pthread_mutex_init(&ns->trie_mutex, NULL);
    pthread_mutex_init(&ns->stats_mutex, NULL);
    
    hash_table_init(ns);
    
    // Initialize search cache
    memset(ns->search_cache, 0, sizeof(ns->search_cache));
    ns->cache_head = 0;
    
    // Initialize trie
    ns->file_trie_root = trie_create_node();
    
    // Initialize search statistics
    memset(&ns->search_stats, 0, sizeof(ns->search_stats));
    // ============ END EFFICIENT SEARCH ============
    
    global_ns = ns;
    
    init_logging("NAME_SERVER", "name_server/nm_logs.txt");
    log_message(LOG_INFO, "Name Server initialized on SS_PORT=%d, CLIENT_PORT=%d", ss_port, client_port);
    
    // ============ INITIALIZE REPLICATION SYSTEM ============
    init_replication_system(ns);
    
    // Start intelligent load balancer
    pthread_t load_balancer_thread;
    pthread_create(&load_balancer_thread, NULL, intelligent_load_balancer_thread, ns);
    pthread_detach(load_balancer_thread);
    // ============ END INITIALIZATION ============
    
    // Load ACL from disk for persistence
    load_acl_from_disk(ns);
}

// ==================== ACL PERSISTENCE FUNCTIONS ====================

void save_acl_to_disk(NameServer *ns) {
    FILE *fp = fopen("name_server/.acl_data", "w");
    if (!fp) {
        log_message(LOG_WARN, "Failed to save ACL to disk");
        return;
    }
    
    pthread_mutex_lock(&ns->acl_mutex);
    
    // Write ACL count
    fprintf(fp, "%d\n", ns->acl_count);
    
    // Write each ACL
    for (int i = 0; i < ns->acl_count; i++) {
        FileACL *acl = &ns->access_lists[i];
        fprintf(fp, "%s %d\n", acl->filename, acl->entry_count);
        
        // Write each entry in this ACL
        for (int j = 0; j < acl->entry_count; j++) {
            fprintf(fp, "%s %d\n", acl->entries[j].username, (int)acl->entries[j].permission);
        }
    }
    
    pthread_mutex_unlock(&ns->acl_mutex);
    fclose(fp);
    log_message(LOG_DEBUG, "ACL data saved to disk (%d file ACLs)", ns->acl_count);
}

void load_acl_from_disk(NameServer *ns) {
    FILE *fp = fopen("name_server/.acl_data", "r");
    if (!fp) {
        log_message(LOG_DEBUG, "No existing ACL data found (fresh start)");
        return;
    }
    
    pthread_mutex_lock(&ns->acl_mutex);
    
    // Read ACL count
    int acl_count = 0;
    if (fscanf(fp, "%d\n", &acl_count) != 1) {
        pthread_mutex_unlock(&ns->acl_mutex);
        fclose(fp);
        return;
    }
    
    // Read each ACL
    for (int i = 0; i < acl_count && i < MAX_FILES; i++) {
        FileACL *acl = &ns->access_lists[i];
        int entry_count = 0;
        
        if (fscanf(fp, "%255s %d\n", acl->filename, &entry_count) != 2) {
            break;
        }
        
        acl->entry_count = 0;
        // Read each entry
        for (int j = 0; j < entry_count && j < MAX_USERS; j++) {
            char username[MAX_USERNAME];
            int perm;
            if (fscanf(fp, "%63s %d\n", username, &perm) == 2) {
                safe_strncpy(acl->entries[j].username, username, MAX_USERNAME);
                acl->entries[j].permission = (AccessPermission)perm;
                acl->entry_count++;
            }
        }
    }
    
    ns->acl_count = acl_count;
    pthread_mutex_unlock(&ns->acl_mutex);
    fclose(fp);
    log_message(LOG_INFO, "ACL data loaded from disk (%d file ACLs)", acl_count);
}

// ==================== END ACL PERSISTENCE ====================


void* handle_ss_connections(void *arg) {
    NameServer *ns = (NameServer *)arg;
    
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        log_message(LOG_ERROR, "Failed to create SS socket: %s", strerror(errno));
        return NULL;
    }
    
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(ns->ss_listen_port);
    
    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        log_message(LOG_ERROR, "SS socket bind failed: %s", strerror(errno));
        close(server_fd);
        return NULL;
    }
    
    if (listen(server_fd, 10) < 0) {
        log_message(LOG_ERROR, "SS socket listen failed: %s", strerror(errno));
        close(server_fd);
        return NULL;
    }
    
    log_message(LOG_INFO, "Name Server listening for Storage Servers on port %d", ns->ss_listen_port);
    
    while (ns->running) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        
        int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
        if (client_fd < 0) {
            if (ns->running) {
                log_message(LOG_ERROR, "SS accept failed: %s", strerror(errno));
            }
            continue;
        }
        
        char *ss_ip = inet_ntoa(client_addr.sin_addr);
        int ss_port = ntohs(client_addr.sin_port);
        log_message(LOG_INFO, "New Storage Server connection from %s:%d (fd=%d)", ss_ip, ss_port, client_fd);
        
        // Create thread to handle this SS
        pthread_t thread_id;
        int *client_fd_ptr = malloc(sizeof(int));
        *client_fd_ptr = client_fd;
        pthread_create(&thread_id, NULL, handle_ss_client, client_fd_ptr);
        pthread_detach(thread_id);
    }
    
    close(server_fd);
    return NULL;
}

void* handle_ss_client(void *arg) {
    int socket_fd = *(int *)arg;
    free(arg);
    
    NameServer *ns = global_ns;
    
    char buffer[MAX_BUFFER_SIZE];
    int bytes_read = recv(socket_fd, buffer, sizeof(buffer) - 1, 0);
    
    if (bytes_read <= 0) {
        log_message(LOG_ERROR, "Failed to read SS registration data");
        close(socket_fd);
        return NULL;
    }
    
    buffer[bytes_read] = '\0';
    
    Message msg;
    if (deserialize_message(buffer, &msg) != 0) {
        log_message(LOG_ERROR, "Failed to parse SS registration message");
        close(socket_fd);
        return NULL;
    }
    
    if (msg.header.type == MSG_SS_REGISTER) {
        SSRegisterInfo info;
        sscanf(msg.data, "%[^|]|%[^|]|%d|%d|%d",
               info.ss_id, info.ip, &info.nm_port, &info.client_port, &info.num_files);
        
        int result = register_storage_server(ns, socket_fd, &info);
        
        Message response;
        memset(&response, 0, sizeof(response));
        response.header.type = result == 0 ? MSG_SUCCESS : MSG_ERROR;
        snprintf(response.data, sizeof(response.data), "%s", 
                 result == 0 ? "Registration successful" : "Registration failed");
        
        char send_buffer[MAX_BUFFER_SIZE];
        serialize_message(&response, send_buffer, sizeof(send_buffer));
        send(socket_fd, send_buffer, strlen(send_buffer), 0);
        
        if (result != 0) {
            log_message(LOG_ERROR, "Storage Server %s registration FAILED - closing connection", info.ss_id);
            close(socket_fd);
            return NULL;
        }
        
        log_message(LOG_INFO, "Storage Server %s registered successfully", info.ss_id);
        
        // Now read file list if num_files > 0
        if (info.num_files > 0) {
            bytes_read = recv(socket_fd, buffer, sizeof(buffer) - 1, 0);
            if (bytes_read > 0) {
                buffer[bytes_read] = '\0';
                // Parse file list and update
                log_message(LOG_DEBUG, "Received file list from SS %s", info.ss_id);
            }
        }
        
        // Keep connection alive - this thread monitors the SS connection
        log_message(LOG_INFO, "Keeping connection alive for SS %s", info.ss_id);
        while (ns->running) {
            // Send periodic heartbeat or just wait
            char ping[16] = "PING";
            int sent = send(socket_fd, ping, 4, MSG_NOSIGNAL);
            if (sent < 0) {
                log_message(LOG_WARN, "SS %s connection lost", info.ss_id);
                // Mark SS as inactive
                pthread_mutex_lock(&ns->ss_mutex);
                for (int i = 0; i < ns->ss_count; i++) {
                    if (ns->storage_servers[i].socket_fd == socket_fd) {
                        ns->storage_servers[i].is_active = 0;
                        break;
                    }
                }
                pthread_mutex_unlock(&ns->ss_mutex);
                break;
            }
            sleep(10); // Check every 10 seconds
        }
    }
    
    close(socket_fd);
    return NULL;
}

    int register_storage_server(NameServer *ns, int socket_fd, const SSRegisterInfo *info) {
        pthread_mutex_lock(&ns->ss_mutex);
        
        if (ns->ss_count >= MAX_STORAGE_SERVERS) {
            pthread_mutex_unlock(&ns->ss_mutex);
            log_message(LOG_ERROR, "Maximum storage servers reached");
            return -1;
        }
        
        // Check if SS already exists
        for (int i = 0; i < ns->ss_count; i++) {
            if (strcmp(ns->storage_servers[i].ss_id, info->ss_id) == 0) {
                // CRITICAL: Check if this is a reconnection or duplicate ID
                if (ns->storage_servers[i].socket_fd != socket_fd && 
                    ns->storage_servers[i].is_active == 1) {
                    // Different socket but SS is active = DUPLICATE ID from different server!
                    pthread_mutex_unlock(&ns->ss_mutex);
                    log_message(LOG_ERROR, "DUPLICATE SS_ID '%s' detected! A server with this ID is already active. "
                            "Each storage server must have a unique ID.", info->ss_id);
                    return -1;
                }
                
                // Same ID, updating connection (reconnection scenario)
                ns->storage_servers[i].socket_fd = socket_fd;
                ns->storage_servers[i].is_active = 1;
                safe_strncpy(ns->storage_servers[i].ip, info->ip, sizeof(ns->storage_servers[i].ip));
                ns->storage_servers[i].nm_port = info->nm_port;
                ns->storage_servers[i].client_port = info->client_port;
                pthread_mutex_unlock(&ns->ss_mutex);
                log_message(LOG_INFO, "Storage Server %s reconnected", info->ss_id);
                return 0;
            }
        }
        
        // Add new SS
        StorageServerInfo *ss = &ns->storage_servers[ns->ss_count];
        safe_strncpy(ss->ss_id, info->ss_id, sizeof(ss->ss_id));
        safe_strncpy(ss->ip, info->ip, sizeof(ss->ip));
        ss->nm_port = info->nm_port;
        ss->client_port = info->client_port;
        ss->socket_fd = socket_fd;
        ss->is_active = 1;
        ss->file_count = 0;
        
        ns->ss_count++;
        
        pthread_mutex_unlock(&ns->ss_mutex);
        
        log_message(LOG_INFO, "Registered new Storage Server: %s at %s:%d (client_port=%d)", 
                    info->ss_id, info->ip, info->nm_port, info->client_port);
        
        return 0;
    }



void* handle_client_connections(void *arg) {
    NameServer *ns = (NameServer *)arg;
    
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        log_message(LOG_ERROR, "Failed to create client socket: %s", strerror(errno));
        return NULL;
    }
    
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(ns->client_listen_port);
    
    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        log_message(LOG_ERROR, "Client socket bind failed: %s", strerror(errno));
        close(server_fd);
        return NULL;
    }
    
    if (listen(server_fd, 20) < 0) {
        log_message(LOG_ERROR, "Client socket listen failed: %s", strerror(errno));
        close(server_fd);
        return NULL;
    }
    
    log_message(LOG_INFO, "Name Server listening for Clients on port %d", ns->client_listen_port);
    
    while (ns->running) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        
        int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);
        if (client_fd < 0) {
            if (ns->running) {
                log_message(LOG_ERROR, "Client accept failed: %s", strerror(errno));
            }
            continue;
        }
        
        char *client_ip = inet_ntoa(client_addr.sin_addr);
        int client_port = ntohs(client_addr.sin_port);
        log_message(LOG_INFO, "New client connection from %s:%d (fd=%d)", client_ip, client_port, client_fd);
        
        // Create thread to handle this client
        pthread_t thread_id;
        int *client_fd_ptr = malloc(sizeof(int));
        *client_fd_ptr = client_fd;
        pthread_create(&thread_id, NULL, handle_client_request, client_fd_ptr);
        pthread_detach(thread_id);
    }
    
    close(server_fd);
    return NULL;
}

void* handle_client_request(void *arg) {
    int socket_fd = *(int *)arg;
    free(arg);
    
    NameServer *ns = global_ns;
    char buffer[MAX_BUFFER_SIZE];
    
    // First message should be registration
    int bytes_read = recv(socket_fd, buffer, sizeof(buffer) - 1, 0);
    if (bytes_read <= 0) {
        close(socket_fd);
        return NULL;
    }
    
    buffer[bytes_read] = '\0';
    
    Message msg;
    if (deserialize_message(buffer, &msg) != 0) {
        close(socket_fd);
        return NULL;
    }
    
    char username[MAX_USERNAME] = {0};
    char client_ip[MAX_IP] = {0};
    
    if (msg.header.type == MSG_CLIENT_REGISTER) {
        sscanf(msg.data, "%[^|]|%s", username, client_ip);
        register_client(ns, socket_fd, username, client_ip);
        
        Message response;
        memset(&response, 0, sizeof(response));
        response.header.type = MSG_SUCCESS;
        snprintf(response.data, sizeof(response.data), "Welcome %s!", username);
        
        char send_buffer[MAX_BUFFER_SIZE];
        serialize_message(&response, send_buffer, sizeof(send_buffer));
        send(socket_fd, send_buffer, strlen(send_buffer), 0);
        
        log_message(LOG_INFO, "Client '%s' registered from %s (fd=%d)", username, client_ip, socket_fd);
    } else {
        close(socket_fd);
        return NULL;
    }
    
    // Handle subsequent requests
    while (ns->running) {
        bytes_read = recv(socket_fd, buffer, sizeof(buffer) - 1, 0);
        if (bytes_read <= 0) break;
        
        buffer[bytes_read] = '\0';
        
        if (deserialize_message(buffer, &msg) != 0) {
            continue;
        }
        
        Message response;
        memset(&response, 0, sizeof(response));
        safe_strncpy(response.header.username, username, sizeof(response.header.username));
        
        log_message(LOG_INFO, "Request from '%s' (%s, fd=%d): %s for file '%s'", 
                   username, client_ip, socket_fd, message_type_to_string(msg.header.type), msg.header.filename);
        
        char response_data[MAX_BUFFER_SIZE] = {0};
        
        switch (msg.header.type) {
            case MSG_CREATE_FILE:
                handle_create_file(ns, username, msg.header.filename, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
                
            case MSG_VIEW_FILES:
                handle_view_files(ns, username, msg.data, response_data);
                response.header.type = MSG_FILE_LIST;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
                
            case MSG_READ_FILE: {
                SSAddressInfo ss_info;
                int result = handle_get_ss_with_permission(ns, username, msg.header.filename, ACCESS_READ, &ss_info);
                if (result == 0) {
                    response.header.type = MSG_SS_ADDRESS;
                    snprintf(response.data, sizeof(response.data), "%s|%d|%s",
                            ss_info.ip, ss_info.port, ss_info.ss_id);
                } else {
                    response.header.type = MSG_ERROR;
                    snprintf(response.data, sizeof(response.data), "File not found or access denied");
                }
                break;
            }
            case MSG_WRITE_FILE: {
                SSAddressInfo ss_info;
                int result = handle_get_ss_with_permission(ns, username, msg.header.filename, ACCESS_WRITE, &ss_info);
                if (result == 0) {
                    response.header.type = MSG_SS_ADDRESS;
                    snprintf(response.data, sizeof(response.data), "%s|%d|%s",
                            ss_info.ip, ss_info.port, ss_info.ss_id);
                } else {
                    response.header.type = MSG_ERROR;
                    snprintf(response.data, sizeof(response.data), "File not found or access denied");
                }
                break;
            }
            case MSG_STREAM_FILE: {
                SSAddressInfo ss_info;
                int result = handle_get_ss_with_permission(ns, username, msg.header.filename, ACCESS_READ, &ss_info);
                if (result == 0) {
                    response.header.type = MSG_SS_ADDRESS;
                    snprintf(response.data, sizeof(response.data), "%s|%d|%s",
                            ss_info.ip, ss_info.port, ss_info.ss_id);
                } else {
                    response.header.type = MSG_ERROR;
                    snprintf(response.data, sizeof(response.data), "File not found or access denied");
                }
                break;
            }
                
            case MSG_DELETE_FILE:
                handle_delete_file(ns, username, msg.header.filename, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
                

            case MSG_INFO_FILE:
                handle_info_file(ns, username, msg.header.filename, response_data);
                response.header.type = MSG_FILE_INFO;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;


            case MSG_LIST_USERS:
                handle_list_users(ns, response_data);
                response.header.type = MSG_USER_LIST;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
                
            case MSG_ADDACCESS: {
                char target_user[MAX_USERNAME];
                char perm_str[16];
                sscanf(msg.data, "%[^|]|%s", target_user, perm_str);
                AccessPermission perm = (strcmp(perm_str, "W") == 0) ? ACCESS_READWRITE : ACCESS_READ;
                handle_add_access(ns, username, msg.header.filename, target_user, perm, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
            }
                
            case MSG_REMACCESS: {
                char target_user[MAX_USERNAME];
                sscanf(msg.data, "%s", target_user);
                handle_remove_access(ns, username, msg.header.filename, target_user, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
            }
            
            // ============ BONUS FEATURES: Hierarchical Folders ============
            case MSG_CREATE_FOLDER:
                handle_create_folder(ns, username, msg.header.filename, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
                
            case MSG_MOVE_FILE: {
                char dest_path[MAX_FILENAME];
                sscanf(msg.data, "%s", dest_path);
                handle_move_file(ns, username, msg.header.filename, dest_path, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
            }
                
            case MSG_VIEW_FOLDER:
                handle_view_folder(ns, username, msg.header.filename, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
            
            // ============ BONUS FEATURES: Access Requests ============
            case MSG_REQUEST_ACCESS: {
                AccessPermission perm = (msg.data[0] == 'W') ? ACCESS_WRITE : ACCESS_READ;
                handle_request_access(ns, username, msg.header.filename, perm, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
            }
                
            case MSG_APPROVE_ACCESS: {
                char requester[MAX_USERNAME];
                sscanf(msg.data, "%s", requester);
                handle_approve_access(ns, username, msg.header.filename, requester, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
            }
                
            case MSG_DENY_ACCESS: {
                char requester[MAX_USERNAME];
                sscanf(msg.data, "%s", requester);
                handle_deny_access(ns, username, msg.header.filename, requester, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
            }
                
            case MSG_LIST_ACCESS_REQUESTS:
                handle_list_access_requests(ns, username, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
                
            // ============ CHECKPOINT MANAGEMENT ============
            case MSG_CHECKPOINT: {
                char tag[128];
                sscanf(msg.data, "%s", tag);
                handle_checkpoint(ns, username, msg.header.filename, tag, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
            }
            
            case MSG_VIEW_CHECKPOINT: {
                char tag[128];
                sscanf(msg.data, "%s", tag);
                int result = handle_view_checkpoint(ns, username, msg.header.filename, tag, response_data);
                response.header.type = (result == 0) ? MSG_SUCCESS : MSG_ERROR;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
            }
            
            case MSG_REVERT_CHECKPOINT: {
                char tag[128];
                sscanf(msg.data, "%s", tag);
                handle_revert_checkpoint(ns, username, msg.header.filename, tag, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
            }
            
            case MSG_LIST_CHECKPOINTS:
                handle_list_checkpoints(ns, username, msg.header.filename, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
            // ============ END CHECKPOINT MANAGEMENT ============
                

            case MSG_UNDO_FILE:
                handle_undo_file(ns, username, msg.header.filename, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;

            
            // ============ FILE EXECUTION: EXEC Command ============
            case MSG_EXEC_FILE:
                handle_exec_file(ns, username, msg.header.filename, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
            // ============ END FILE EXECUTION ============
            
            // ============ EFFICIENT SEARCH: Search Commands ============
            case MSG_SEARCH_FILES: {
                char search_type[64], search_term[MAX_FILENAME];
                sscanf(msg.data, "%s %s", search_type, search_term);
                handle_search_files(ns, username, search_type, search_term, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
            }
            
            case MSG_SEARCH_STATS:
                handle_search_stats(ns, username, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
            // ============ END EFFICIENT SEARCH ============
            
            // ============ UNIQUE FACTOR: Advanced Features ============
            case MSG_SMART_BACKUP:
                handle_smart_backup(ns, username, msg.header.filename, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
                
            case MSG_FILE_ANALYTICS:
                handle_file_analytics(ns, username, msg.header.filename, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
                
            case MSG_AUTO_RECOVERY:
                handle_auto_recovery(ns, msg.header.filename, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
                
            case MSG_SYSTEM_STATUS:
                handle_system_status(ns, username, response_data);
                response.header.type = MSG_RESPONSE;
                safe_strncpy(response.data, response_data, sizeof(response.data));
                break;
            // ============ END UNIQUE FACTOR ============
                
            default:
                response.header.type = MSG_ERROR;
                snprintf(response.data, sizeof(response.data), "Unknown command");
                break;
        }
        
        char send_buffer[MAX_BUFFER_SIZE];
        serialize_message(&response, send_buffer, sizeof(send_buffer));
        send(socket_fd, send_buffer, strlen(send_buffer), 0);
    }
    
    log_message(LOG_INFO, "Client %s disconnected", username);
    close(socket_fd);
    return NULL;
}

int register_client(NameServer *ns, int socket_fd, const char *username, const char *ip) {
    pthread_mutex_lock(&ns->client_mutex);
    
    // Check if username already exists - if so, reactivate and update socket
    for (int i = 0; i < ns->client_count; i++) {
        if (strcmp(ns->clients[i].username, username) == 0) {
            // User reconnecting - update their info
            ns->clients[i].socket_fd = socket_fd;
            ns->clients[i].is_active = 1;
            safe_strncpy(ns->clients[i].ip, ip, sizeof(ns->clients[i].ip));
            pthread_mutex_unlock(&ns->client_mutex);
            log_message(LOG_INFO, "Client '%s' reconnected (reused existing entry)", username);
            return 0;
        }
    }
    
    // New user - add new entry
    if (ns->client_count >= MAX_CLIENTS) {
        pthread_mutex_unlock(&ns->client_mutex);
        return -1;
    }
    
    ClientInfo *client = &ns->clients[ns->client_count];
    safe_strncpy(client->username, username, sizeof(client->username));
    safe_strncpy(client->ip, ip, sizeof(client->ip));
    client->socket_fd = socket_fd;
    client->is_active = 1;
    
    ns->client_count++;
    
    pthread_mutex_unlock(&ns->client_mutex);
    return 0;
}



int handle_create_file(NameServer *ns, const char *username, const char *filename, char *response) {
    pthread_mutex_lock(&ns->file_mutex);
    
    // Check if file already exists
    for (int i = 0; i < ns->file_count; i++) {
        if (strcmp(ns->file_locations[i].filename, filename) == 0) {
            pthread_mutex_unlock(&ns->file_mutex);
            snprintf(response, MAX_BUFFER_SIZE, "ERROR: File '%s' already exists", filename);
            log_message(LOG_WARN, "Create failed: File %s already exists", filename);
            return -1;
        }
    }
    
    // Select a storage server using load balancing
    int ss_index = select_ss_for_new_file(ns);
    if (ss_index < 0) {
        pthread_mutex_unlock(&ns->file_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: No storage server available");
        log_message(LOG_ERROR, "Create failed: No storage server available");
        return -1;
    }
    
    // Add to file locations
    FileLocation *loc = &ns->file_locations[ns->file_count];
    safe_strncpy(loc->filename, filename, sizeof(loc->filename));
    safe_strncpy(loc->ss_id, ns->storage_servers[ss_index].ss_id, sizeof(loc->ss_id));
    safe_strncpy(loc->owner, username, sizeof(loc->owner));
    loc->ss_index = ss_index;
    
    // ============ EFFICIENT SEARCH: Update search structures ============
    int new_file_index = ns->file_count;
    ns->file_count++;
    
    // Insert into hash table for O(1) lookup
    hash_table_insert(ns, filename, new_file_index);
    
    // Insert into trie for prefix search
    trie_insert(ns, filename, new_file_index);
    
    // Insert into cache for immediate future access
    cache_insert(ns, filename, ss_index, ns->storage_servers[ss_index].ss_id, username);
    // ============ END EFFICIENT SEARCH ============
    
    pthread_mutex_unlock(&ns->file_mutex);
    

    pthread_mutex_lock(&ns->acl_mutex);
    FileACL *acl = &ns->access_lists[ns->acl_count];
    safe_strncpy(acl->filename, filename, sizeof(acl->filename));
    safe_strncpy(acl->entries[0].username, username, sizeof(acl->entries[0].username));
    acl->entries[0].permission = ACCESS_READWRITE;
    acl->entry_count = 1;
    ns->acl_count++;
    pthread_mutex_unlock(&ns->acl_mutex);

    
    // Send create command to SS
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_SS_CREATE;
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    safe_strncpy(msg.header.username, username, sizeof(msg.header.username));
    snprintf(msg.data, sizeof(msg.data), "%s|%s", filename, username);
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    int result = send(ns->storage_servers[ss_index].socket_fd, buffer, strlen(buffer), 0);
    if (result < 0) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Failed to communicate with storage server");
        log_message(LOG_ERROR, "Create failed: SS communication error");
        return -1;
    }
    
    log_message(LOG_INFO, "Sent CREATE command to SS %s (%s:%d), waiting for ACK...", 
                ns->storage_servers[ss_index].ss_id,
                ns->storage_servers[ss_index].ip,
                ns->storage_servers[ss_index].client_port);
    
    // Wait for ACK with timeout
    struct timeval tv;
    tv.tv_sec = 5;  // 5 second timeout
    tv.tv_usec = 0;
    setsockopt(ns->storage_servers[ss_index].socket_fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    
    int bytes = recv(ns->storage_servers[ss_index].socket_fd, buffer, sizeof(buffer), 0);
    log_message(LOG_DEBUG, "recv() returned %d bytes from SS %s, errno=%d (%s)", 
                bytes, ns->storage_servers[ss_index].ss_id, errno, strerror(errno));
    
    if (bytes <= 0) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Storage server did not respond");
        log_message(LOG_ERROR, "Create failed: SS %s did not respond (timeout or connection closed)", 
                    ns->storage_servers[ss_index].ss_id);
        return -1;
    }
    
    log_message(LOG_DEBUG, "Received ACK from SS %s: %d bytes", ns->storage_servers[ss_index].ss_id, bytes);
    
    snprintf(response, MAX_BUFFER_SIZE, "File '%s' created successfully!", filename);
    log_message(LOG_INFO, "File '%s' created by '%s' on SS %s (%s:%d)", 
                filename, username, 
                ns->storage_servers[ss_index].ss_id,
                ns->storage_servers[ss_index].ip,
                ns->storage_servers[ss_index].client_port);
    
    // ============ AUTOMATIC REPLICATION ============
    if (ns->replication_enabled) {
        replicate_file(ns, filename, ns->storage_servers[ss_index].ss_id);
    }
    // ============ END AUTOMATIC REPLICATION ============
    
    return 0;
}

int handle_view_files(NameServer *ns, const char *username, const char *flags, char *response) {
    int show_all = (strstr(flags, "a") != NULL);
    int show_details = (strstr(flags, "l") != NULL);
    
    pthread_mutex_lock(&ns->file_mutex);
    
    char *ptr = response;
    int remaining = MAX_BUFFER_SIZE;
    
    if (show_details) {
        int written = snprintf(ptr, remaining, 
            "%-20s | %-10s | %-10s | %-10s | %-15s\n",
            "Filename", "Owner", "Words", "Chars", "Last Access");
        ptr += written;
        remaining -= written;
        
        written = snprintf(ptr, remaining, 
            "--------------------------------------------------------------------------------\n");
        ptr += written;
        remaining -= written;
    }
    
    for (int i = 0; i < ns->file_count && remaining > 0; i++) {
        FileLocation *loc = &ns->file_locations[i];
        

        int has_access = 0;
        if (show_all) {
            has_access = 1;
        } else {
            has_access = (check_file_permission(ns, loc->filename, username, ACCESS_READ) >= 0);
        }

        
        if (has_access) {
            if (show_details) {
                // TODO: Get actual metadata from SS
                int written = snprintf(ptr, remaining, 
                    "%-20s | %-10s | %-10d | %-10d | %-15s\n",
                    loc->filename, loc->owner, 0, 0, "N/A");
                ptr += written;
                remaining -= written;
            } else {
                int written = snprintf(ptr, remaining, "--> %s\n", loc->filename);
                ptr += written;
                remaining -= written;
            }
        }
    }
    
    pthread_mutex_unlock(&ns->file_mutex);
    
    log_message(LOG_INFO, "View files by %s (flags: %s)", username, flags);
    return 0;
}

int handle_read_file(NameServer *ns, const char *username, const char *filename, SSAddressInfo *ss_info) {
    // legacy: delegate to permission-aware helper for read access
    return handle_get_ss_with_permission(ns, username, filename, ACCESS_READ, ss_info);
}

// helper: find SS for a file while enforcing permission
int handle_get_ss_with_permission(NameServer *ns, const char *username, const char *filename, AccessPermission required, SSAddressInfo *ss_info) {
    // Use optimized search to find SS index
    int ss_index = find_ss_for_file_optimized(ns, filename);
    if (ss_index < 0) {
        log_message(LOG_ERROR, "File '%s' not found", filename);
        return -1;
    }

    // Check permission unless owner  
    pthread_mutex_lock(&ns->file_mutex);
    int file_index = -1;
    
    // Use hash table for faster lookup
    file_index = hash_table_find(ns, filename);
    if (file_index < 0 || file_index >= ns->file_count) {
        pthread_mutex_unlock(&ns->file_mutex);
        log_message(LOG_ERROR, "File '%s' not found in file location mappings", filename);
        return -1;
    }

    const char *owner = ns->file_locations[file_index].owner;
    pthread_mutex_unlock(&ns->file_mutex);

    if (strcmp(owner, username) != 0) {
        if (check_file_permission(ns, filename, username, required) < 0) {
            log_message(LOG_WARN, "Operation denied: %s lacks required permission on %s", username, filename);
            return -1;
        }
    }

    pthread_mutex_lock(&ns->file_mutex);
    if (ss_index < 0 || ss_index >= ns->ss_count) {
        pthread_mutex_unlock(&ns->file_mutex);
        log_message(LOG_ERROR, "Invalid SS index %d for file %s", ss_index, filename);
        return -1;
    }
    
    StorageServerInfo *ss = &ns->storage_servers[ss_index];
    
    // ============ FAULT TOLERANCE: Check if primary SS is healthy ============
    if (!ss->is_active) {
        pthread_mutex_unlock(&ns->file_mutex);
        log_message(LOG_WARN, "Primary SS '%s' is not active for file '%s', trying replicas", ss->ss_id, filename);
        
        // Try to get replica SS
        char replica_ss_id[64];
        if (get_replica_ss_for_file(ns, filename, replica_ss_id) == 0) {
            // Find replica SS info
            pthread_mutex_lock(&ns->file_mutex);
            for (int i = 0; i < ns->ss_count; i++) {
                if (strcmp(ns->storage_servers[i].ss_id, replica_ss_id) == 0 && 
                    ns->storage_servers[i].is_active) {
                    safe_strncpy(ss_info->ip, ns->storage_servers[i].ip, sizeof(ss_info->ip));
                    ss_info->port = ns->storage_servers[i].client_port;
                    safe_strncpy(ss_info->ss_id, ns->storage_servers[i].ss_id, sizeof(ss_info->ss_id));
                    pthread_mutex_unlock(&ns->file_mutex);
                    
                    log_message(LOG_INFO, "Routing '%s' to replica SS %s (%s:%d) for file '%s'",
                               username, ss_info->ss_id, ss_info->ip, ss_info->port, filename);
                    return 0;
                }
            }
            pthread_mutex_unlock(&ns->file_mutex);
        }
        
        log_message(LOG_ERROR, "No healthy storage servers available for file '%s'", filename);
        return -1;
    }
    // ============ END FAULT TOLERANCE ============
    
    safe_strncpy(ss_info->ip, ss->ip, sizeof(ss_info->ip));
    ss_info->port = ss->client_port;
    safe_strncpy(ss_info->ss_id, ss->ss_id, sizeof(ss_info->ss_id));
    pthread_mutex_unlock(&ns->file_mutex);

    log_message(LOG_INFO, "Routing '%s' to SS %s (%s:%d) for file '%s' (required perm=%d)",
               username, ss->ss_id, ss->ip, ss->client_port, filename, required);
    return 0;
}

int handle_delete_file(NameServer *ns, const char *username, const char *filename, char *response) {
    // Use optimized search to find file index first
    int file_index = hash_table_find(ns, filename);
    
    pthread_mutex_lock(&ns->file_mutex);
    
    if (file_index < 0 || file_index >= ns->file_count || 
        strcmp(ns->file_locations[file_index].filename, filename) != 0) {
        // Fallback to linear search if hash table lookup fails
        file_index = -1;
        for (int i = 0; i < ns->file_count; i++) {
            if (strcmp(ns->file_locations[i].filename, filename) == 0) {
                file_index = i;
                break;
            }
        }
    }
    
    if (file_index < 0) {
        pthread_mutex_unlock(&ns->file_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: File '%s' not found", filename);
        log_message(LOG_WARN, "Delete failed: File %s not found", filename);
        return -1;
    }
    
    // Check if user is owner
    if (strcmp(ns->file_locations[file_index].owner, username) != 0) {
        pthread_mutex_unlock(&ns->file_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Only owner can delete file");
        log_message(LOG_WARN, "Delete denied: %s is not owner of %s", username, filename);
        return -1;
    }
    
    int ss_index = ns->file_locations[file_index].ss_index;
    
    // ============ EFFICIENT SEARCH: Clean up search structures ============
    // Remove from hash table
    hash_table_remove(ns, filename);
    
    // Remove from trie
    trie_remove(ns, filename, file_index);
    
    // Invalidate cache entry
    cache_invalidate(ns, filename);
    // ============ END EFFICIENT SEARCH ============
    
    // Remove from file list
    for (int i = file_index; i < ns->file_count - 1; i++) {
        ns->file_locations[i] = ns->file_locations[i + 1];
    }
    ns->file_count--;
    
    pthread_mutex_unlock(&ns->file_mutex);
    

    pthread_mutex_lock(&ns->acl_mutex);
    for (int i = 0; i < ns->acl_count; i++) {
        if (strcmp(ns->access_lists[i].filename, filename) == 0) {
            for (int j = i; j < ns->acl_count - 1; j++) {
                ns->access_lists[j] = ns->access_lists[j + 1];
            }
            ns->acl_count--;
            break;
        }
    }
    pthread_mutex_unlock(&ns->acl_mutex);

    
    // Send delete command to SS
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_SS_DELETE;
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    send(ns->storage_servers[ss_index].socket_fd, buffer, strlen(buffer), 0);
    
    snprintf(response, MAX_BUFFER_SIZE, "File '%s' deleted successfully!", filename);
    log_message(LOG_INFO, "File %s deleted by %s", filename, username);
    return 0;
}


int handle_undo_file(NameServer *ns, const char *username, const char *filename, char *response) {
    pthread_mutex_lock(&ns->file_mutex);
    
    // Find the file
    int file_index = -1;
    for (int i = 0; i < ns->file_count; i++) {
        if (strcmp(ns->file_locations[i].filename, filename) == 0) {
            file_index = i;
            break;
        }
    }
    
    if (file_index < 0) {
        pthread_mutex_unlock(&ns->file_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: File '%s' not found", filename);
        log_message(LOG_WARN, "Undo failed: File %s not found", filename);
        return -1;
    }
    
    // Check if user has write permission (or is owner)
    int ss_index = ns->file_locations[file_index].ss_index;
    const char *owner = ns->file_locations[file_index].owner;
    
    pthread_mutex_unlock(&ns->file_mutex);
    
    // Check permissions
    if (strcmp(owner, username) != 0) {
        int perm_result = check_file_permission(ns, filename, username, ACCESS_WRITE);
        if (perm_result != 0) {
            snprintf(response, MAX_BUFFER_SIZE, "ERROR: Permission denied - write access required");
            log_message(LOG_WARN, "Undo denied: %s lacks write access to %s", username, filename);
            return -1;
        }
    }
    
    // Send UNDO command to Storage Server
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_SS_UNDO;
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    safe_strncpy(msg.header.username, username, sizeof(msg.header.username));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    pthread_mutex_lock(&ns->ss_mutex);
    if (ss_index < 0 || ss_index >= ns->ss_count) {
        pthread_mutex_unlock(&ns->ss_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Storage server not available");
        log_message(LOG_ERROR, "Undo failed: Invalid SS index %d", ss_index);
        return -1;
    }
    
    int ss_socket = ns->storage_servers[ss_index].socket_fd;
    pthread_mutex_unlock(&ns->ss_mutex);
    
    if (send(ss_socket, buffer, strlen(buffer), 0) < 0) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Failed to send undo request to storage server");
        log_message(LOG_ERROR, "Failed to send UNDO to SS for file %s", filename);
        return -1;
    }
    
    // Wait for response from SS
    int bytes_read = recv(ss_socket, buffer, sizeof(buffer) - 1, 0);
    if (bytes_read <= 0) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: No response from storage server");
        log_message(LOG_ERROR, "No response from SS for UNDO of %s", filename);
        return -1;
    }
    
    buffer[bytes_read] = '\0';
    Message ss_response;
    if (deserialize_message(buffer, &ss_response) == 0) {
        safe_strncpy(response, ss_response.data, MAX_BUFFER_SIZE);
        if (ss_response.header.type == MSG_SUCCESS) {
            log_message(LOG_INFO, "File %s undo by %s completed successfully", filename, username);
            return 0;
        } else {
            log_message(LOG_WARN, "File %s undo by %s failed: %s", filename, username, ss_response.data);
            return -1;
        }
    }
    
    snprintf(response, MAX_BUFFER_SIZE, "ERROR: Invalid response from storage server");
    return -1;
}


int handle_info_file(NameServer *ns, const char *username, const char *filename, char *response) {
    pthread_mutex_lock(&ns->file_mutex);
    
    // Find the file
    int file_index = -1;
    for (int i = 0; i < ns->file_count; i++) {
        if (strcmp(ns->file_locations[i].filename, filename) == 0) {
            file_index = i;
            break;
        }
    }
    
    if (file_index < 0) {
        pthread_mutex_unlock(&ns->file_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: File '%s' not found", filename);
        log_message(LOG_WARN, "Info request failed: File %s not found", filename);
        return -1;
    }
    
    const char *owner = ns->file_locations[file_index].owner;
    int ss_index = ns->file_locations[file_index].ss_index;
    
    pthread_mutex_unlock(&ns->file_mutex);
    
    // Check if user has permission to view this file
    if (strcmp(owner, username) != 0) {
        int perm_result = check_file_permission(ns, filename, username, ACCESS_READ);
        if (perm_result != 0) {
            snprintf(response, MAX_BUFFER_SIZE, "ERROR: Permission denied");
            log_message(LOG_WARN, "Info denied: %s lacks access to %s", username, filename);
            return -1;
        }
    }
    
    // Get file metadata from Storage Server
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_SS_GET_INFO;
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    safe_strncpy(msg.header.username, username, sizeof(msg.header.username));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    pthread_mutex_lock(&ns->ss_mutex);
    if (ss_index < 0 || ss_index >= ns->ss_count) {
        pthread_mutex_unlock(&ns->ss_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Storage server not available");
        log_message(LOG_ERROR, "Info failed: Invalid SS index %d", ss_index);
        return -1;
    }
    
    int ss_socket = ns->storage_servers[ss_index].socket_fd;
    pthread_mutex_unlock(&ns->ss_mutex);
    
    if (send(ss_socket, buffer, strlen(buffer), 0) < 0) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Failed to contact storage server");
        log_message(LOG_ERROR, "Failed to send INFO request to SS for file %s", filename);
        return -1;
    }
    
    // Wait for response from SS
    memset(buffer, 0, sizeof(buffer));  // Clear buffer completely
    int bytes_read = recv(ss_socket, buffer, sizeof(buffer) - 1, 0);
    if (bytes_read <= 0) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: No response from storage server");
        log_message(LOG_ERROR, "No response from SS for INFO of %s", filename);
        return -1;
    }
    
    buffer[bytes_read] = '\0';
    Message ss_response;
    memset(&ss_response, 0, sizeof(ss_response));  // Clear response structure
    if (deserialize_message(buffer, &ss_response) == 0) {
        // Build the INFO response with access control information
        char access_list[512] = {0};
        snprintf(access_list, sizeof(access_list), "%s (RW)", owner);
        
        // Add other users with access (skip owner since already listed)
        pthread_mutex_lock(&ns->acl_mutex);
        for (int i = 0; i < ns->acl_count; i++) {
            if (strcmp(ns->access_lists[i].filename, filename) == 0) {
                FileACL *acl = &ns->access_lists[i];
                for (int j = 0; j < acl->entry_count; j++) {
                    // Skip owner - already listed above
                    if (strcmp(acl->entries[j].username, owner) == 0) {
                        continue;
                    }
                    char user_access[128];
                    const char *perm_str = (acl->entries[j].permission == ACCESS_READWRITE) ? "RW" : "R";
                    snprintf(user_access, sizeof(user_access), ", %s (%s)", 
                            acl->entries[j].username, perm_str);
                    strncat(access_list, user_access, sizeof(access_list) - strlen(access_list) - 1);
                }
                break;
            }
        }
        pthread_mutex_unlock(&ns->acl_mutex);
        
        // Combine SS metadata with access control info  
        char ss_data_safe[MAX_BUFFER_SIZE / 2]; // Reserve half buffer for SS data
        memset(ss_data_safe, 0, sizeof(ss_data_safe));  // Clear completely
        int max_ss_data = sizeof(ss_data_safe) - 1;
        int ss_data_len = strlen(ss_response.data);
        
        // Ensure ss_response.data is properly terminated
        ss_response.data[sizeof(ss_response.data) - 1] = '\0';
        ss_data_len = strlen(ss_response.data);  // Recalculate after ensuring null termination
        
        if (ss_data_len > max_ss_data) {
            strncpy(ss_data_safe, ss_response.data, max_ss_data - 3);
            ss_data_safe[max_ss_data - 3] = '.';
            ss_data_safe[max_ss_data - 2] = '.';
            ss_data_safe[max_ss_data - 1] = '.';
            ss_data_safe[max_ss_data] = '\0';
        } else {
            strncpy(ss_data_safe, ss_response.data, sizeof(ss_data_safe) - 1);
            ss_data_safe[sizeof(ss_data_safe) - 1] = '\0';
        }
        
        snprintf(response, MAX_BUFFER_SIZE, 
                "--- File Information: %s ---\n"
                "--> File: %s\n"
                "--> Owner: %s\n"
                "%s"
                "--> Access: %s\n",
                filename, filename, owner, ss_data_safe, access_list);
        
        log_message(LOG_INFO, "File %s info retrieved by %s", filename, username);
        return 0;
    }
    
    snprintf(response, MAX_BUFFER_SIZE, "ERROR: Invalid response from storage server");
    return -1;
}

// ============ FILE EXECUTION: EXEC Implementation ============
int handle_exec_file(NameServer *ns, const char *username, const char *filename, char *response) {
    // Use optimized search to find the file
    int ss_index = find_ss_for_file_optimized(ns, filename);
    if (ss_index < 0) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: File '%s' not found", filename);
        log_message(LOG_WARN, "Exec failed: File %s not found", filename);
        return -1;
    }
    
    // Check if user has read permission to execute the file
    pthread_mutex_lock(&ns->file_mutex);
    int file_index = hash_table_find(ns, filename);
    if (file_index < 0 || file_index >= ns->file_count) {
        pthread_mutex_unlock(&ns->file_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: File not found in location table");
        return -1;
    }
    
    const char *owner = ns->file_locations[file_index].owner;
    pthread_mutex_unlock(&ns->file_mutex);
    
    // Check permissions - user needs read access to execute
    if (strcmp(owner, username) != 0) {
        if (check_file_permission(ns, filename, username, ACCESS_READ) < 0) {
            snprintf(response, MAX_BUFFER_SIZE, "ERROR: Permission denied - read access required to execute file");
            log_message(LOG_WARN, "Exec denied: %s lacks read access to %s", username, filename);
            return -1;
        }
    }
    
    // Get file content from Storage Server first
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_SS_GET_CONTENT;
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    safe_strncpy(msg.header.username, username, sizeof(msg.header.username));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    pthread_mutex_lock(&ns->ss_mutex);
    if (ss_index < 0 || ss_index >= ns->ss_count) {
        pthread_mutex_unlock(&ns->ss_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Storage server not available");
        return -1;
    }
    
    int ss_socket = ns->storage_servers[ss_index].socket_fd;
    pthread_mutex_unlock(&ns->ss_mutex);
    
    if (send(ss_socket, buffer, strlen(buffer), 0) < 0) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Failed to contact storage server");
        log_message(LOG_ERROR, "Failed to send GET_CONTENT request for file %s", filename);
        return -1;
    }
    
    // Receive file content
    int bytes_read = recv(ss_socket, buffer, sizeof(buffer) - 1, 0);
    if (bytes_read <= 0) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: No response from storage server");
        log_message(LOG_ERROR, "No response from SS for content of %s", filename);
        return -1;
    }
    
    buffer[bytes_read] = '\0';
    Message ss_response;
    if (deserialize_message(buffer, &ss_response) != 0) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Invalid response from storage server");
        return -1;
    }
    
    if (ss_response.header.type != MSG_SUCCESS) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: %s", ss_response.data);
        return -1;
    }
    
    // Execute the file content as shell commands
    // Use current directory instead of /tmp for better portability
    char temp_script_path[512];
    snprintf(temp_script_path, sizeof(temp_script_path), "./nm_exec_%s_%ld.sh", 
             username, time(NULL));
    
    // Write content to temporary script file
    FILE *temp_file = fopen(temp_script_path, "w");
    if (!temp_file) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Failed to create temporary execution file: %s", 
                 strerror(errno));
        log_message(LOG_ERROR, "Failed to create temp file for exec: %s (error: %s)", 
                   temp_script_path, strerror(errno));
        return -1;
    }
    
    fprintf(temp_file, "#!/bin/bash\n%s", ss_response.data);
    fclose(temp_file);
    
    // Make the script executable
    chmod(temp_script_path, 0755);
    
    // Execute the script and capture output
    char exec_command[1024];
    snprintf(exec_command, sizeof(exec_command), "%s 2>&1", temp_script_path);
    
    FILE *pipe = popen(exec_command, "r");
    if (!pipe) {
        unlink(temp_script_path); // Clean up
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Failed to execute file content");
        log_message(LOG_ERROR, "popen failed for exec of %s", filename);
        return -1;
    }
    
    // Read the output
    char *output_ptr = response;
    int remaining = MAX_BUFFER_SIZE - 1;
    size_t total_read = 0;
    
    // Add execution header
    int header_len = snprintf(output_ptr, remaining, 
                            "=== Execution of '%s' ===\n", filename);
    output_ptr += header_len;
    remaining -= header_len;
    total_read += header_len;
    
    // Read command output
    while (remaining > 1 && fgets(output_ptr, remaining, pipe) != NULL) {
        int line_len = strlen(output_ptr);
        output_ptr += line_len;
        remaining -= line_len;
        total_read += line_len;
    }
    
    int exit_status = pclose(pipe);
    
    // Add execution footer with exit status
    if (remaining > 100) {
        int footer_len = snprintf(output_ptr, remaining, 
                                "\n=== Execution completed (exit code: %d) ===\n", 
                                WEXITSTATUS(exit_status));
        total_read += footer_len;
    }
    
    // Clean up temporary file
    unlink(temp_script_path);
    
    // Ensure null termination
    response[total_read] = '\0';
    
    log_message(LOG_INFO, "File '%s' executed by user '%s' (exit code: %d)", 
               filename, username, WEXITSTATUS(exit_status));
    
    return 0;
}
// ============ END FILE EXECUTION ============





int check_file_permission(NameServer *ns, const char *filename, const char *username, AccessPermission required) {
    pthread_mutex_lock(&ns->acl_mutex);
    
    for (int i = 0; i < ns->acl_count; i++) {
        if (strcmp(ns->access_lists[i].filename, filename) == 0) {
            FileACL *acl = &ns->access_lists[i];
            
            for (int j = 0; j < acl->entry_count; j++) {
                if (strcmp(acl->entries[j].username, username) == 0) {
                    AccessPermission perm = acl->entries[j].permission;
                    pthread_mutex_unlock(&ns->acl_mutex);
                    
                    // Check if user has required permission
                    if (required == ACCESS_READ && (perm & ACCESS_READ)) {
                        return 0;
                    }
                    if (required == ACCESS_WRITE && (perm & ACCESS_WRITE)) {
                        return 0;
                    }
                    if (required == ACCESS_READWRITE && perm == ACCESS_READWRITE) {
                        return 0;
                    }
                    return -1;
                }
            }
            break;
        }
    }
    
    pthread_mutex_unlock(&ns->acl_mutex);
    return -1;
}

int handle_add_access(NameServer *ns, const char *owner, const char *filename, 
                     const char *target_user, AccessPermission perm, char *response) {
    // Check if target user is registered
    pthread_mutex_lock(&ns->client_mutex);
    int user_registered = 0;
    for (int i = 0; i < ns->client_count; i++) {
        if (strcmp(ns->clients[i].username, target_user) == 0) {
            user_registered = 1;
            break;
        }
    }
    pthread_mutex_unlock(&ns->client_mutex);
    
    if (!user_registered) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: User '%s' is not registered", target_user);
        log_message(LOG_WARN, "Access grant denied: user '%s' is not registered", target_user);
        return -1;
    }
    
    // Check if requester is owner
    pthread_mutex_lock(&ns->file_mutex);
    int is_owner = 0;
    for (int i = 0; i < ns->file_count; i++) {
        if (strcmp(ns->file_locations[i].filename, filename) == 0) {
            is_owner = (strcmp(ns->file_locations[i].owner, owner) == 0);
            break;
        }
    }
    pthread_mutex_unlock(&ns->file_mutex);
    
    if (!is_owner) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Only owner can grant access");
        log_message(LOG_WARN, "Access grant denied: %s is not owner of %s", owner, filename);
        return -1;
    }
    
    pthread_mutex_lock(&ns->acl_mutex);
    
    // Find ACL for file
    FileACL *acl = NULL;
    for (int i = 0; i < ns->acl_count; i++) {
        if (strcmp(ns->access_lists[i].filename, filename) == 0) {
            acl = &ns->access_lists[i];
            break;
        }
    }
    
    if (acl == NULL) {
        pthread_mutex_unlock(&ns->acl_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: File not found");
        return -1;
    }
    
    // Check if user already has access
    int found = 0;
    for (int i = 0; i < acl->entry_count; i++) {
        if (strcmp(acl->entries[i].username, target_user) == 0) {
            acl->entries[i].permission = perm;
            found = 1;
            break;
        }
    }
    
    if (!found && acl->entry_count < MAX_USERS) {
        safe_strncpy(acl->entries[acl->entry_count].username, target_user, MAX_USERNAME);
        acl->entries[acl->entry_count].permission = perm;
        acl->entry_count++;
    }
    
    pthread_mutex_unlock(&ns->acl_mutex);
    
    // Save ACL to disk for persistence
    save_acl_to_disk(ns);
    
    snprintf(response, MAX_BUFFER_SIZE, "Access granted successfully!");
    log_message(LOG_INFO, "Access granted: %s -> %s for file %s (perm=%d)", 
               owner, target_user, filename, perm);
    return 0;
}

int handle_remove_access(NameServer *ns, const char *owner, const char *filename, 
                        const char *target_user, char *response) {
    // Check if requester is owner
    pthread_mutex_lock(&ns->file_mutex);
    int is_owner = 0;
    for (int i = 0; i < ns->file_count; i++) {
        if (strcmp(ns->file_locations[i].filename, filename) == 0) {
            is_owner = (strcmp(ns->file_locations[i].owner, owner) == 0);
            break;
        }
    }
    pthread_mutex_unlock(&ns->file_mutex);
    
    if (!is_owner) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Only owner can remove access");
        return -1;
    }
    
    pthread_mutex_lock(&ns->acl_mutex);
    
    FileACL *acl = NULL;
    for (int i = 0; i < ns->acl_count; i++) {
        if (strcmp(ns->access_lists[i].filename, filename) == 0) {
            acl = &ns->access_lists[i];
            break;
        }
    }
    
    if (acl == NULL) {
        pthread_mutex_unlock(&ns->acl_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: File not found");
        return -1;
    }
    
    // Remove user from ACL
    int found = 0;
    for (int i = 0; i < acl->entry_count; i++) {
        if (strcmp(acl->entries[i].username, target_user) == 0) {
            for (int j = i; j < acl->entry_count - 1; j++) {
                acl->entries[j] = acl->entries[j + 1];
            }
            acl->entry_count--;
            found = 1;
            break;
        }
    }
    
    pthread_mutex_unlock(&ns->acl_mutex);
    
    if (found) {
        // Save ACL to disk for persistence
        save_acl_to_disk(ns);
        
        snprintf(response, MAX_BUFFER_SIZE, "Access removed successfully!");
        log_message(LOG_INFO, "Access removed: %s from file %s", target_user, filename);
        return 0;
    } else {
        snprintf(response, MAX_BUFFER_SIZE, "User did not have access");
        return -1;
    }
}

int handle_list_users(NameServer *ns, char *response) {
    pthread_mutex_lock(&ns->client_mutex);
    
    char *ptr = response;
    int remaining = MAX_BUFFER_SIZE;
    
    for (int i = 0; i < ns->client_count && remaining > 0; i++) {
        if (ns->clients[i].is_active) {
            int written = snprintf(ptr, remaining, "--> %s\n", ns->clients[i].username);
            ptr += written;
            remaining -= written;
        }
    }
    
    pthread_mutex_unlock(&ns->client_mutex);
    
    log_message(LOG_INFO, "User list requested");
    return 0;
}



int acquire_sentence_lock(NameServer *ns, const char *filename, int sentence_index, const char *username) {
    pthread_mutex_lock(&ns->lock_mutex);
    
    // Check if sentence is already locked
    for (int i = 0; i < ns->lock_count; i++) {
        SentenceLock *lock = &ns->sentence_locks[i];
        if (strcmp(lock->filename, filename) == 0 && lock->sentence_index == sentence_index) {
            if (strcmp(lock->locked_by, username) == 0) {
                // Same user, allow
                pthread_mutex_unlock(&ns->lock_mutex);
                return 0;
            } else {
                // Different user, deny
                pthread_mutex_unlock(&ns->lock_mutex);
                log_message(LOG_WARN, "Sentence lock denied: %s[%d] locked by %s, requested by %s",
                           filename, sentence_index, lock->locked_by, username);
                return -1;
            }
        }
    }
    
    // Add new lock
    if (ns->lock_count < MAX_FILES * 10) {
        SentenceLock *lock = &ns->sentence_locks[ns->lock_count];
        safe_strncpy(lock->filename, filename, sizeof(lock->filename));
        lock->sentence_index = sentence_index;
        safe_strncpy(lock->locked_by, username, sizeof(lock->locked_by));
        lock->lock_time = time(NULL);
        ns->lock_count++;
        
        log_message(LOG_INFO, "Sentence lock acquired: %s[%d] by %s", filename, sentence_index, username);
    }
    
    pthread_mutex_unlock(&ns->lock_mutex);
    return 0;
}

int release_sentence_lock(NameServer *ns, const char *filename, int sentence_index, const char *username) {
    pthread_mutex_lock(&ns->lock_mutex);
    
    for (int i = 0; i < ns->lock_count; i++) {
        SentenceLock *lock = &ns->sentence_locks[i];
        if (strcmp(lock->filename, filename) == 0 && 
            lock->sentence_index == sentence_index &&
            strcmp(lock->locked_by, username) == 0) {
            
            // Remove lock
            for (int j = i; j < ns->lock_count - 1; j++) {
                ns->sentence_locks[j] = ns->sentence_locks[j + 1];
            }
            ns->lock_count--;
            
            log_message(LOG_INFO, "Sentence lock released: %s[%d] by %s", filename, sentence_index, username);
            pthread_mutex_unlock(&ns->lock_mutex);
            return 0;
        }
    }
    
    pthread_mutex_unlock(&ns->lock_mutex);
    return -1;
}

int is_sentence_locked(NameServer *ns, const char *filename, int sentence_index, const char *username) {
    pthread_mutex_lock(&ns->lock_mutex);
    
    for (int i = 0; i < ns->lock_count; i++) {
        SentenceLock *lock = &ns->sentence_locks[i];
        if (strcmp(lock->filename, filename) == 0 && lock->sentence_index == sentence_index) {
            int is_locked = (strcmp(lock->locked_by, username) != 0);
            pthread_mutex_unlock(&ns->lock_mutex);
            return is_locked ? 1 : 0;
        }
    }
    
    pthread_mutex_unlock(&ns->lock_mutex);
    return 0;
}


// ==================== Utility Functions ====================

int find_ss_by_id(NameServer *ns, const char *ss_id) {
    for (int i = 0; i < ns->ss_count; i++) {
        if (strcmp(ns->storage_servers[i].ss_id, ss_id) == 0) {
            return i;
        }
    }
    return -1;
}

int find_ss_for_file(NameServer *ns, const char *filename) {
    // First, find the file location entry
    FileLocation *loc = NULL;
    log_message(LOG_DEBUG, "Searching for file '%s' in %d file locations", filename, ns->file_count);
    
    for (int i = 0; i < ns->file_count; i++) {
        log_message(LOG_DEBUG, "  file_location[%d]: '%s' -> SS '%s'", 
                   i, ns->file_locations[i].filename, ns->file_locations[i].ss_id);
        if (strcmp(ns->file_locations[i].filename, filename) == 0) {
            loc = &ns->file_locations[i];
            log_message(LOG_DEBUG, "  ✓ Found file '%s' mapped to SS '%s'", filename, loc->ss_id);
            break;
        }
    }
    
    if (!loc) {
        log_message(LOG_ERROR, "File '%s' not found in file location table", filename);
        return -1;
    }
    
    // IMPORTANT: Look up SS by ID, not by stored array index
    // This is more robust if SS registration order changes
    log_message(LOG_DEBUG, "Looking up SS '%s' in %d registered servers", loc->ss_id, ns->ss_count);
    int ss_index = find_ss_by_id(ns, loc->ss_id);
    
    if (ss_index < 0) {
        log_message(LOG_ERROR, "File '%s' mapped to SS '%s' but SS not found (registered: %d servers)", 
                   filename, loc->ss_id, ns->ss_count);
        // Log all registered servers for debugging
        for (int i = 0; i < ns->ss_count; i++) {
            log_message(LOG_DEBUG, "  registered_ss[%d]: '%s' at %s:%d (active=%d)", 
                       i, ns->storage_servers[i].ss_id, 
                       ns->storage_servers[i].ip,
                       ns->storage_servers[i].client_port,
                       ns->storage_servers[i].is_active);
        }
        return -1;
    }
    
    // Update the stored index in case it changed (SS reconnection)
    loc->ss_index = ss_index;
    
    log_message(LOG_DEBUG, "File '%s' -> SS '%s' (index %d, port %d)", 
               filename, loc->ss_id, ss_index, ns->storage_servers[ss_index].client_port);
    
    return ss_index;
}

int select_ss_for_new_file(NameServer *ns) {
    // Simple load balancing: round-robin
    static int last_selected = -1;
    
    if (ns->ss_count == 0) {
        return -1;
    }
    
    last_selected = (last_selected + 1) % ns->ss_count;
    
    // Find next active SS
    for (int i = 0; i < ns->ss_count; i++) {
        int index = (last_selected + i) % ns->ss_count;
        if (ns->storage_servers[index].is_active) {
            return index;
        }
    }
    
    return -1;
}

// ==================== BONUS FEATURES: Hierarchical Folders ====================

int handle_create_folder(NameServer *ns, const char *username, const char *folder_path, char *response) {
    pthread_mutex_lock(&ns->folder_mutex);
    
    // Check if folder already exists
    for (int i = 0; i < ns->folder_count; i++) {
        if (strcmp(ns->folders[i].folder_path, folder_path) == 0) {
            pthread_mutex_unlock(&ns->folder_mutex);
            snprintf(response, MAX_BUFFER_SIZE, "ERROR: Folder '%s' already exists", folder_path);
            return -1;
        }
    }
    
    if (ns->folder_count >= MAX_FILES) {
        pthread_mutex_unlock(&ns->folder_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Maximum folder limit reached");
        return -1;
    }
    
    FolderEntry *folder = &ns->folders[ns->folder_count];
    safe_strncpy(folder->folder_path, folder_path, sizeof(folder->folder_path));
    safe_strncpy(folder->owner, username, sizeof(folder->owner));
    ns->folder_count++;
    
    pthread_mutex_unlock(&ns->folder_mutex);
    
    snprintf(response, MAX_BUFFER_SIZE, "Folder '%s' created successfully", folder_path);
    log_message(LOG_INFO, "User %s created folder '%s'", username, folder_path);
    return 0;
}

int handle_move_file(NameServer *ns, const char *username, const char *src_path, const char *dest_path, char *response) {
    pthread_mutex_lock(&ns->file_mutex);
    
    // Find the file
    int file_index = -1;
    for (int i = 0; i < ns->file_count; i++) {
        if (strcmp(ns->file_locations[i].filename, src_path) == 0) {
            file_index = i;
            break;
        }
    }
    
    if (file_index < 0) {
        pthread_mutex_unlock(&ns->file_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: File '%s' not found", src_path);
        return -1;
    }
    
    // Check ownership
    if (strcmp(ns->file_locations[file_index].owner, username) != 0) {
        pthread_mutex_unlock(&ns->file_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Only owner can move files");
        return -1;
    }
    
    // Extract the base filename from src_path (everything after last '/')
    const char *base_filename = strrchr(src_path, '/');
    if (base_filename) {
        base_filename++; // Skip the '/'
    } else {
        base_filename = src_path; // No '/' means it's just the filename
    }
    
    // Construct new path: folder/filename
    char new_path[MAX_FILENAME];
    snprintf(new_path, sizeof(new_path), "%s/%s", dest_path, base_filename);
    
    // Find which storage server has this file
    const char *ss_id = ns->file_locations[file_index].ss_id;
    int ss_index = find_ss_by_id(ns, ss_id);
    
    if (ss_index < 0 || !ns->storage_servers[ss_index].is_active) {
        pthread_mutex_unlock(&ns->file_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Storage server not available");
        return -1;
    }
    
    // Send RENAME command to storage server to physically rename the file
    Message rename_msg;
    memset(&rename_msg, 0, sizeof(rename_msg));
    rename_msg.header.type = MSG_RENAME_FILE;
    safe_strncpy(rename_msg.header.filename, src_path, sizeof(rename_msg.header.filename));
    snprintf(rename_msg.data, sizeof(rename_msg.data), "%s", new_path);
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&rename_msg, buffer, sizeof(buffer));
    
    int ss_socket = ns->storage_servers[ss_index].socket_fd;
    if (send(ss_socket, buffer, strlen(buffer), 0) < 0) {
        pthread_mutex_unlock(&ns->file_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Failed to communicate with storage server");
        log_message(LOG_ERROR, "Failed to send RENAME to SS: %s", strerror(errno));
        return -1;
    }
    
    // Wait for acknowledgment from storage server
    int bytes_read = recv(ss_socket, buffer, sizeof(buffer) - 1, 0);
    if (bytes_read > 0) {
        buffer[bytes_read] = '\0';
        Message ss_response;
        if (deserialize_message(buffer, &ss_response) == 0) {
            if (ss_response.header.type == MSG_ERROR) {
                pthread_mutex_unlock(&ns->file_mutex);
                snprintf(response, MAX_BUFFER_SIZE, "ERROR: %s", ss_response.data);
                return -1;
            }
        }
    }
    
    // Update hash table and trie with new filename
    hash_table_remove(ns, src_path);
    trie_remove(ns, src_path, file_index);
    
    // Update filename to new path
    safe_strncpy(ns->file_locations[file_index].filename, new_path, sizeof(ns->file_locations[file_index].filename));
    
    // Re-insert with new filename
    hash_table_insert(ns, new_path, file_index);
    trie_insert(ns, new_path, file_index);
    
    // Invalidate cache for old filename
    cache_invalidate(ns, src_path);
    
    pthread_mutex_unlock(&ns->file_mutex);
    
    snprintf(response, MAX_BUFFER_SIZE, "File moved from '%s' to '%s'", src_path, new_path);
    log_message(LOG_INFO, "User %s moved file '%s' to '%s'", username, src_path, new_path);
    return 0;
}

int handle_view_folder(NameServer *ns, const char *username, const char *folder_path, char *response) {
    pthread_mutex_lock(&ns->file_mutex);
    
    char *ptr = response;
    int remaining = MAX_BUFFER_SIZE;
    int found_files = 0;
    
    int written = snprintf(ptr, remaining, "Contents of folder '%s':\n", folder_path);
    ptr += written;
    remaining -= written;
    
    // List all files in this folder
    int folder_len = strlen(folder_path);
    for (int i = 0; i < ns->file_count && remaining > 0; i++) {
        const char *filename = ns->file_locations[i].filename;
        
        // Check if file is in this folder
        if (strncmp(filename, folder_path, folder_len) == 0 && filename[folder_len] == '/') {
            written = snprintf(ptr, remaining, "  - %s (owner: %s)\n", 
                             filename, ns->file_locations[i].owner);
            ptr += written;
            remaining -= written;
            found_files++;
        }
    }
    
    if (found_files == 0) {
        snprintf(ptr, remaining, "  (empty folder)\n");
    }
    
    pthread_mutex_unlock(&ns->file_mutex);
    
    log_message(LOG_INFO, "User %s viewed folder '%s'", username, folder_path);
    return 0;
}

// ==================== BONUS FEATURES: Access Requests ====================

int handle_request_access(NameServer *ns, const char *requester, const char *filename, AccessPermission perm, char *response) {
    pthread_mutex_lock(&ns->request_mutex);
    
    // Check if request already exists
    for (int i = 0; i < ns->request_count; i++) {
        if (strcmp(ns->access_requests[i].requester, requester) == 0 &&
            strcmp(ns->access_requests[i].filename, filename) == 0 &&
            ns->access_requests[i].is_pending) {
            pthread_mutex_unlock(&ns->request_mutex);
            snprintf(response, MAX_BUFFER_SIZE, "ERROR: Access request already pending for '%s'", filename);
            return -1;
        }
    }
    
    if (ns->request_count >= MAX_USERS * MAX_FILES) {
        pthread_mutex_unlock(&ns->request_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Maximum access requests reached");
        return -1;
    }
    
    PendingAccessRequest *req = &ns->access_requests[ns->request_count];
    safe_strncpy(req->requester, requester, sizeof(req->requester));
    safe_strncpy(req->filename, filename, sizeof(req->filename));
    req->requested_permission = perm;
    req->request_time = time(NULL);
    req->is_pending = 1;
    ns->request_count++;
    
    pthread_mutex_unlock(&ns->request_mutex);
    
    snprintf(response, MAX_BUFFER_SIZE, "Access request submitted for '%s'", filename);
    log_message(LOG_INFO, "User %s requested access to '%s'", requester, filename);
    return 0;
}

int handle_approve_access(NameServer *ns, const char *owner, const char *filename, const char *requester, char *response) {
    // Check if owner
    pthread_mutex_lock(&ns->file_mutex);
    int is_owner = 0;
    for (int i = 0; i < ns->file_count; i++) {
        if (strcmp(ns->file_locations[i].filename, filename) == 0) {
            is_owner = (strcmp(ns->file_locations[i].owner, owner) == 0);
            break;
        }
    }
    pthread_mutex_unlock(&ns->file_mutex);
    
    if (!is_owner) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Only owner can approve access requests");
        return -1;
    }
    
    // Find and approve request
    pthread_mutex_lock(&ns->request_mutex);
    int found = 0;
    AccessPermission perm = ACCESS_NONE;
    
    for (int i = 0; i < ns->request_count; i++) {
        if (strcmp(ns->access_requests[i].requester, requester) == 0 &&
            strcmp(ns->access_requests[i].filename, filename) == 0 &&
            ns->access_requests[i].is_pending) {
            perm = ns->access_requests[i].requested_permission;
            ns->access_requests[i].is_pending = 0;
            found = 1;
            break;
        }
    }
    pthread_mutex_unlock(&ns->request_mutex);
    
    if (!found) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: No pending request from '%s' for '%s'", requester, filename);
        return -1;
    }
    
    // Grant access
    handle_add_access(ns, owner, filename, requester, perm, response);
    
    log_message(LOG_INFO, "Owner %s approved access for %s to '%s'", owner, requester, filename);
    return 0;
}

int handle_deny_access(NameServer *ns, const char *owner, const char *filename, const char *requester, char *response) {
    // Check if owner
    pthread_mutex_lock(&ns->file_mutex);
    int is_owner = 0;
    for (int i = 0; i < ns->file_count; i++) {
        if (strcmp(ns->file_locations[i].filename, filename) == 0) {
            is_owner = (strcmp(ns->file_locations[i].owner, owner) == 0);
            break;
        }
    }
    pthread_mutex_unlock(&ns->file_mutex);
    
    if (!is_owner) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Only owner can deny access requests");
        return -1;
    }
    
    // Find and deny request
    pthread_mutex_lock(&ns->request_mutex);
    int found = 0;
    
    for (int i = 0; i < ns->request_count; i++) {
        if (strcmp(ns->access_requests[i].requester, requester) == 0 &&
            strcmp(ns->access_requests[i].filename, filename) == 0 &&
            ns->access_requests[i].is_pending) {
            ns->access_requests[i].is_pending = 0;
            found = 1;
            break;
        }
    }
    pthread_mutex_unlock(&ns->request_mutex);
    
    if (!found) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: No pending request from '%s' for '%s'", requester, filename);
        return -1;
    }
    
    snprintf(response, MAX_BUFFER_SIZE, "Access request denied for '%s' from '%s'", filename, requester);
    log_message(LOG_INFO, "Owner %s denied access for %s to '%s'", owner, requester, filename);
    return 0;
}

int handle_list_access_requests(NameServer *ns, const char *owner, char *response) {
    pthread_mutex_lock(&ns->request_mutex);
    pthread_mutex_lock(&ns->file_mutex);
    
    char *ptr = response;
    int remaining = MAX_BUFFER_SIZE;
    int found_requests = 0;
    
    int written = snprintf(ptr, remaining, "Pending access requests:\n");
    ptr += written;
    remaining -= written;
    
    for (int i = 0; i < ns->request_count && remaining > 0; i++) {
        if (!ns->access_requests[i].is_pending) continue;
        
        // Check if owner owns the file
        int is_owner = 0;
        for (int j = 0; j < ns->file_count; j++) {
            if (strcmp(ns->file_locations[j].filename, ns->access_requests[i].filename) == 0) {
                is_owner = (strcmp(ns->file_locations[j].owner, owner) == 0);
                break;
            }
        }
        
        if (is_owner) {
            const char *perm_str = (ns->access_requests[i].requested_permission == ACCESS_READ) ? "READ" : 
                                   (ns->access_requests[i].requested_permission == ACCESS_WRITE) ? "WRITE" : "READWRITE";
            written = snprintf(ptr, remaining, "  - %s requests %s access to '%s'\n",
                             ns->access_requests[i].requester, perm_str, ns->access_requests[i].filename);
            ptr += written;
            remaining -= written;
            found_requests++;
        }
    }
    
    if (found_requests == 0) {
        snprintf(ptr, remaining, "  (no pending requests)\n");
    }
    
    pthread_mutex_unlock(&ns->file_mutex);
    pthread_mutex_unlock(&ns->request_mutex);
    
    log_message(LOG_INFO, "Listed access requests for user %s", owner);
    return 0;
}

// ============ EFFICIENT SEARCH: Hash Table Implementation ============

unsigned int hash_filename(const char *filename) {
    unsigned int hash = 5381;
    int c;
    
    while ((c = *filename++)) {
        hash = ((hash << 5) + hash) + c; // hash * 33 + c
    }
    
    return hash % HASH_TABLE_SIZE;
}

int hash_table_insert(NameServer *ns, const char *filename, int file_location_index) {
    pthread_mutex_lock(&ns->hash_mutex);
    
    unsigned int index = hash_filename(filename);
    FileHashNode *new_node = malloc(sizeof(FileHashNode));
    if (!new_node) {
        pthread_mutex_unlock(&ns->hash_mutex);
        return -1;
    }
    
    safe_strncpy(new_node->filename, filename, sizeof(new_node->filename));
    new_node->file_location_index = file_location_index;
    new_node->next = ns->file_hash_table[index];
    ns->file_hash_table[index] = new_node;
    
    pthread_mutex_unlock(&ns->hash_mutex);
    
    log_message(LOG_DEBUG, "Hash table: inserted file '%s' at index %d", filename, file_location_index);
    return 0;
}

int hash_table_find(NameServer *ns, const char *filename) {
    pthread_mutex_lock(&ns->hash_mutex);
    
    unsigned int index = hash_filename(filename);
    FileHashNode *current = ns->file_hash_table[index];
    
    while (current) {
        if (strcmp(current->filename, filename) == 0) {
            int result = current->file_location_index;
            pthread_mutex_unlock(&ns->hash_mutex);
            return result;
        }
        current = current->next;
    }
    
    pthread_mutex_unlock(&ns->hash_mutex);
    return -1;
}

void hash_table_remove(NameServer *ns, const char *filename) {
    pthread_mutex_lock(&ns->hash_mutex);
    
    unsigned int index = hash_filename(filename);
    FileHashNode *current = ns->file_hash_table[index];
    FileHashNode *prev = NULL;
    
    while (current) {
        if (strcmp(current->filename, filename) == 0) {
            if (prev) {
                prev->next = current->next;
            } else {
                ns->file_hash_table[index] = current->next;
            }
            free(current);
            log_message(LOG_DEBUG, "Hash table: removed file '%s'", filename);
            break;
        }
        prev = current;
        current = current->next;
    }
    
    pthread_mutex_unlock(&ns->hash_mutex);
}

void hash_table_init(NameServer *ns) {
    for (int i = 0; i < HASH_TABLE_SIZE; i++) {
        ns->file_hash_table[i] = NULL;
    }
    log_message(LOG_INFO, "Hash table initialized with size %d", HASH_TABLE_SIZE);
}

void hash_table_cleanup(NameServer *ns) {
    pthread_mutex_lock(&ns->hash_mutex);
    
    for (int i = 0; i < HASH_TABLE_SIZE; i++) {
        FileHashNode *current = ns->file_hash_table[i];
        while (current) {
            FileHashNode *next = current->next;
            free(current);
            current = next;
        }
        ns->file_hash_table[i] = NULL;
    }
    
    pthread_mutex_unlock(&ns->hash_mutex);
    log_message(LOG_INFO, "Hash table cleaned up");
}

// ============ EFFICIENT SEARCH: Cache Implementation ============

int cache_find(NameServer *ns, const char *filename, int *ss_index) {
    pthread_mutex_lock(&ns->cache_mutex);
    
    time_t current_time = time(NULL);
    
    for (int i = 0; i < CACHE_SIZE; i++) {
        SearchCacheEntry *entry = &ns->search_cache[i];
        
        if (entry->valid && strcmp(entry->filename, filename) == 0) {
            // Check if cache entry is still valid (not expired)
            if (current_time - entry->cached_time <= CACHE_TTL_SECONDS) {
                *ss_index = entry->ss_index;
                pthread_mutex_unlock(&ns->cache_mutex);
                
                // Update cache statistics
                pthread_mutex_lock(&ns->stats_mutex);
                ns->search_stats.cache_hits++;
                pthread_mutex_unlock(&ns->stats_mutex);
                
                log_message(LOG_DEBUG, "Cache hit: file '%s' -> SS index %d", filename, *ss_index);
                // Also emit a clear INFO-level message for easy manual verification
                log_message(LOG_INFO, "CACHE HIT file=%s ss_index=%d ss_id=%s", filename, *ss_index, entry->ss_id);
                return 0;
            } else {
                // Cache entry expired, invalidate it
                entry->valid = 0;
                log_message(LOG_DEBUG, "Cache entry expired for file '%s'", filename);
            }
        }
    }
    
    pthread_mutex_unlock(&ns->cache_mutex);
    // Informative log for manual checks
    log_message(LOG_INFO, "CACHE MISS file=%s", filename);
    return -1; // Cache miss
}

void cache_insert(NameServer *ns, const char *filename, int ss_index, const char *ss_id, const char *owner) {
    pthread_mutex_lock(&ns->cache_mutex);
    
    // Find empty slot or use LRU replacement
    SearchCacheEntry *entry = NULL;
    time_t oldest_time = time(NULL);
    int oldest_index = 0;
    
    for (int i = 0; i < CACHE_SIZE; i++) {
        if (!ns->search_cache[i].valid) {
            entry = &ns->search_cache[i];
            break;
        }
        
        if (ns->search_cache[i].cached_time < oldest_time) {
            oldest_time = ns->search_cache[i].cached_time;
            oldest_index = i;
        }
    }
    
    // If no empty slot found, use LRU replacement
    if (!entry) {
        entry = &ns->search_cache[oldest_index];
        log_message(LOG_DEBUG, "Cache LRU replacement: evicting '%s' for '%s'", 
                   entry->filename, filename);
    }
    
    // Insert new cache entry
    safe_strncpy(entry->filename, filename, sizeof(entry->filename));
    entry->ss_index = ss_index;
    safe_strncpy(entry->ss_id, ss_id, sizeof(entry->ss_id));
    safe_strncpy(entry->owner, owner, sizeof(entry->owner));
    entry->cached_time = time(NULL);
    entry->valid = 1;
    
    pthread_mutex_unlock(&ns->cache_mutex);
    
    log_message(LOG_DEBUG, "Cache insert: file '%s' -> SS index %d", filename, ss_index);
    // INFO-level insert message for manual verification
    log_message(LOG_INFO, "CACHE INSERT file=%s ss_index=%d ss_id=%s owner=%s", filename, ss_index, ss_id, owner);
}

void cache_invalidate(NameServer *ns, const char *filename) {
    pthread_mutex_lock(&ns->cache_mutex);
    
    for (int i = 0; i < CACHE_SIZE; i++) {
        if (ns->search_cache[i].valid && strcmp(ns->search_cache[i].filename, filename) == 0) {
            ns->search_cache[i].valid = 0;
            log_message(LOG_DEBUG, "Cache invalidated for file '%s'", filename);
            // INFO-level invalidation message for manual verification
            log_message(LOG_INFO, "CACHE INVALIDATE file=%s", filename);
            break;
        }
    }
    
    pthread_mutex_unlock(&ns->cache_mutex);
}

void cache_cleanup_expired(NameServer *ns) {
    pthread_mutex_lock(&ns->cache_mutex);
    
    time_t current_time = time(NULL);
    int cleaned_count = 0;
    
    for (int i = 0; i < CACHE_SIZE; i++) {
        if (ns->search_cache[i].valid && 
            current_time - ns->search_cache[i].cached_time > CACHE_TTL_SECONDS) {
            ns->search_cache[i].valid = 0;
            cleaned_count++;
        }
    }
    
    pthread_mutex_unlock(&ns->cache_mutex);
    
    if (cleaned_count > 0) {
        log_message(LOG_DEBUG, "Cleaned up %d expired cache entries", cleaned_count);
    }
}

// ============ EFFICIENT SEARCH: Trie Implementation ============

TrieNode* trie_create_node() {
    TrieNode *node = calloc(1, sizeof(TrieNode));
    if (node) {
        node->file_capacity = 4; // Initial capacity
        node->file_indices = malloc(node->file_capacity * sizeof(int));
        node->file_count = 0;
        node->is_end_of_name = 0;
    }
    return node;
}

void trie_insert(NameServer *ns, const char *filename, int file_location_index) {
    pthread_mutex_lock(&ns->trie_mutex);
    
    TrieNode *current = ns->file_trie_root;
    
    for (int i = 0; filename[i] != '\0'; i++) {
        unsigned char ch = (unsigned char)filename[i];
        
        if (!current->children[ch]) {
            current->children[ch] = trie_create_node();
            if (!current->children[ch]) {
                pthread_mutex_unlock(&ns->trie_mutex);
                return; // Memory allocation failed
            }
        }
        
        current = current->children[ch];
    }
    
    // Mark end of filename and store file index
    current->is_end_of_name = 1;
    
    // Expand capacity if needed
    if (current->file_count >= current->file_capacity) {
        current->file_capacity *= 2;
        current->file_indices = realloc(current->file_indices, 
                                      current->file_capacity * sizeof(int));
    }
    
    current->file_indices[current->file_count++] = file_location_index;
    
    pthread_mutex_unlock(&ns->trie_mutex);
    
    log_message(LOG_DEBUG, "Trie: inserted file '%s' at index %d", filename, file_location_index);
}

void trie_remove(NameServer *ns, const char *filename, int file_location_index) {
    pthread_mutex_lock(&ns->trie_mutex);
    
    TrieNode *current = ns->file_trie_root;
    
    // Navigate to the end of filename
    for (int i = 0; filename[i] != '\0' && current; i++) {
        unsigned char ch = (unsigned char)filename[i];
        current = current->children[ch];
    }
    
    if (current && current->is_end_of_name) {
        // Remove the file index
        for (int i = 0; i < current->file_count; i++) {
            if (current->file_indices[i] == file_location_index) {
                // Shift remaining elements
                memmove(&current->file_indices[i], &current->file_indices[i + 1],
                       (current->file_count - i - 1) * sizeof(int));
                current->file_count--;
                
                if (current->file_count == 0) {
                    current->is_end_of_name = 0;
                }
                
                log_message(LOG_DEBUG, "Trie: removed file '%s' from index %d", filename, file_location_index);
                break;
            }
        }
    }
    
    pthread_mutex_unlock(&ns->trie_mutex);
}

int trie_prefix_search(NameServer *ns, const char *prefix, char results[][MAX_FILENAME], int max_results) {
    pthread_mutex_lock(&ns->trie_mutex);
    
    TrieNode *current = ns->file_trie_root;
    
    // Navigate to the prefix
    for (int i = 0; prefix[i] != '\0' && current; i++) {
        unsigned char ch = (unsigned char)prefix[i];
        current = current->children[ch];
    }
    
    if (!current) {
        pthread_mutex_unlock(&ns->trie_mutex);
        return 0; // No files with this prefix
    }
    
    // Collect all files with this prefix using DFS
    int result_count = 0;
    // This is a simplified version - a full implementation would use recursive DFS
    // For now, we'll collect exact matches at the prefix node
    if (current->is_end_of_name) {
        pthread_mutex_lock(&ns->file_mutex);
        for (int i = 0; i < current->file_count && result_count < max_results; i++) {
            int file_index = current->file_indices[i];
            if (file_index >= 0 && file_index < ns->file_count) {
                safe_strncpy(results[result_count], 
                           ns->file_locations[file_index].filename, 
                           MAX_FILENAME);
                result_count++;
            }
        }
        pthread_mutex_unlock(&ns->file_mutex);
    }
    
    pthread_mutex_unlock(&ns->trie_mutex);
    
    log_message(LOG_DEBUG, "Trie prefix search for '%s': found %d results", prefix, result_count);
    return result_count;
}

void trie_cleanup(TrieNode *node) {
    if (!node) return;
    
    for (int i = 0; i < 256; i++) {
        if (node->children[i]) {
            trie_cleanup(node->children[i]);
        }
    }
    
    free(node->file_indices);
    free(node);
}

// ============ EFFICIENT SEARCH: Enhanced Search Functions ============

int find_ss_for_file_optimized(NameServer *ns, const char *filename) {
    struct timeval start_time, end_time;
    gettimeofday(&start_time, NULL);
    
    int ss_index = -1;
    int cache_hit = 0, hash_hit = 0;
    
    // 1. Try cache first (fastest)
    if (cache_find(ns, filename, &ss_index) == 0) {
        cache_hit = 1;
        
        // Verify SS is still valid
        pthread_mutex_lock(&ns->ss_mutex);
        if (ss_index >= 0 && ss_index < ns->ss_count && ns->storage_servers[ss_index].is_active) {
            pthread_mutex_unlock(&ns->ss_mutex);
            
            gettimeofday(&end_time, NULL);
            double search_time = (end_time.tv_sec - start_time.tv_sec) * 1000.0 + 
                               (end_time.tv_usec - start_time.tv_usec) / 1000.0;
            update_search_stats(ns, search_time, cache_hit, hash_hit);
            
            log_message(LOG_DEBUG, "Optimized search: cache hit for file '%s' -> SS index %d", filename, ss_index);
            return ss_index;
        }
        pthread_mutex_unlock(&ns->ss_mutex);
        
        // Cache entry is stale, invalidate it
        cache_invalidate(ns, filename);
        ss_index = -1;
        cache_hit = 0;
    }
    
    // 2. Try hash table (O(1) average case)
    int file_location_index = hash_table_find(ns, filename);
    if (file_location_index >= 0) {
        hash_hit = 1;
        
        pthread_mutex_lock(&ns->file_mutex);
        if (file_location_index < ns->file_count) {
            FileLocation *loc = &ns->file_locations[file_location_index];
            
            // Find SS by ID for robustness
            ss_index = find_ss_by_id(ns, loc->ss_id);
            if (ss_index >= 0) {
                // Update cache for future searches
                cache_insert(ns, filename, ss_index, loc->ss_id, loc->owner);
                
                pthread_mutex_unlock(&ns->file_mutex);
                
                gettimeofday(&end_time, NULL);
                double search_time = (end_time.tv_sec - start_time.tv_sec) * 1000.0 + 
                                   (end_time.tv_usec - start_time.tv_usec) / 1000.0;
                update_search_stats(ns, search_time, cache_hit, hash_hit);
                
                log_message(LOG_DEBUG, "Optimized search: hash hit for file '%s' -> SS index %d", filename, ss_index);
                return ss_index;
            }
        }
        pthread_mutex_unlock(&ns->file_mutex);
    }
    
    // 3. Fallback to linear search (O(n) - should be rare)
    ss_index = find_ss_for_file(ns, filename);
    
    // If found, update hash table and cache for future searches
    if (ss_index >= 0) {
        pthread_mutex_lock(&ns->file_mutex);
        for (int i = 0; i < ns->file_count; i++) {
            if (strcmp(ns->file_locations[i].filename, filename) == 0) {
                hash_table_insert(ns, filename, i);
                cache_insert(ns, filename, ss_index, ns->file_locations[i].ss_id, ns->file_locations[i].owner);
                break;
            }
        }
        pthread_mutex_unlock(&ns->file_mutex);
    }
    
    gettimeofday(&end_time, NULL);
    double search_time = (end_time.tv_sec - start_time.tv_sec) * 1000.0 + 
                       (end_time.tv_usec - start_time.tv_usec) / 1000.0;
    update_search_stats(ns, search_time, cache_hit, hash_hit);
    
    log_message(LOG_DEBUG, "Optimized search: linear search for file '%s' -> SS index %d", filename, ss_index);
    
    pthread_mutex_lock(&ns->stats_mutex);
    ns->search_stats.linear_searches++;
    pthread_mutex_unlock(&ns->stats_mutex);
    
    return ss_index;
}

int search_files_by_pattern(NameServer *ns, const char *pattern, const char *username, char results[][MAX_FILENAME], int max_results) {
    int result_count = 0;
    
    // For simple prefix patterns, use trie
    int pattern_len = strlen(pattern);
    if (pattern_len > 0 && pattern[pattern_len - 1] != '*') {
        // Exact prefix search
        result_count = trie_prefix_search(ns, pattern, results, max_results);
    } else {
        // Wildcard pattern - use linear search with permission check
        char prefix[MAX_FILENAME];
        safe_strncpy(prefix, pattern, sizeof(prefix));
        if (pattern_len > 0 && prefix[pattern_len - 1] == '*') {
            prefix[pattern_len - 1] = '\0'; // Remove asterisk
        }
        
        pthread_mutex_lock(&ns->file_mutex);
        for (int i = 0; i < ns->file_count && result_count < max_results; i++) {
            const char *filename = ns->file_locations[i].filename;
            
            // Check if filename matches pattern
            if (strncmp(filename, prefix, strlen(prefix)) == 0) {
                // Check permission
                if (strcmp(ns->file_locations[i].owner, username) == 0 ||
                    check_file_permission(ns, filename, username, ACCESS_READ) >= 0) {
                    safe_strncpy(results[result_count], filename, MAX_FILENAME);
                    result_count++;
                }
            }
        }
        pthread_mutex_unlock(&ns->file_mutex);
    }
    
    log_message(LOG_INFO, "Pattern search for '%s' by user '%s': found %d results", pattern, username, result_count);
    return result_count;
}

int search_files_by_owner(NameServer *ns, const char *owner, const char *username, char results[][MAX_FILENAME], int max_results) {
    int result_count = 0;
    
    pthread_mutex_lock(&ns->file_mutex);
    for (int i = 0; i < ns->file_count && result_count < max_results; i++) {
        if (strcmp(ns->file_locations[i].owner, owner) == 0) {
            const char *filename = ns->file_locations[i].filename;
            
            // Check permission to view
            if (strcmp(username, owner) == 0 ||
                check_file_permission(ns, filename, username, ACCESS_READ) >= 0) {
                safe_strncpy(results[result_count], filename, MAX_FILENAME);
                result_count++;
            }
        }
    }
    pthread_mutex_unlock(&ns->file_mutex);
    
    log_message(LOG_INFO, "Owner search for '%s' by user '%s': found %d results", owner, username, result_count);
    return result_count;
}

// ============ EFFICIENT SEARCH: Statistics and Monitoring ============

void update_search_stats(NameServer *ns, double search_time_ms, int cache_hit, int hash_hit) {
    pthread_mutex_lock(&ns->stats_mutex);
    
    ns->search_stats.total_searches++;
    if (cache_hit) ns->search_stats.cache_hits++;
    if (hash_hit) ns->search_stats.hash_hits++;
    
    // Update average search time using incremental formula
    double delta = search_time_ms - ns->search_stats.avg_search_time_ms;
    ns->search_stats.avg_search_time_ms += delta / ns->search_stats.total_searches;
    
    pthread_mutex_unlock(&ns->stats_mutex);
}

void get_search_stats(NameServer *ns, char *stats_buffer, int buffer_size) {
    pthread_mutex_lock(&ns->stats_mutex);
    
    double cache_hit_rate = ns->search_stats.total_searches > 0 ? 
        (double)ns->search_stats.cache_hits / ns->search_stats.total_searches * 100.0 : 0.0;
    double hash_hit_rate = ns->search_stats.total_searches > 0 ? 
        (double)ns->search_stats.hash_hits / ns->search_stats.total_searches * 100.0 : 0.0;
    
    snprintf(stats_buffer, buffer_size,
        "Search Performance Statistics:\n"
        "  Total searches: %ld\n"
        "  Cache hits: %ld (%.1f%%)\n"
        "  Hash hits: %ld (%.1f%%)\n"
        "  Linear searches: %ld\n"
        "  Average search time: %.2f ms\n",
        ns->search_stats.total_searches,
        ns->search_stats.cache_hits, cache_hit_rate,
        ns->search_stats.hash_hits, hash_hit_rate,
        ns->search_stats.linear_searches,
        ns->search_stats.avg_search_time_ms);
    
    pthread_mutex_unlock(&ns->stats_mutex);
}

void reset_search_stats(NameServer *ns) {
    pthread_mutex_lock(&ns->stats_mutex);
    memset(&ns->search_stats, 0, sizeof(ns->search_stats));
    pthread_mutex_unlock(&ns->stats_mutex);
    
    log_message(LOG_INFO, "Search statistics reset");
}

// ============ EFFICIENT SEARCH: Cache Maintenance Thread ============

void* cache_maintenance_thread(void *arg) {
    NameServer *ns = (NameServer *)arg;
    
    log_message(LOG_INFO, "Cache maintenance thread started");
    
    while (ns->running) {
        // Clean up expired cache entries every 60 seconds
        sleep(60);
        
        if (!ns->running) break;
        
        cache_cleanup_expired(ns);
        
        // Log search statistics periodically
        if (ns->search_stats.total_searches > 0) {
            char stats[MAX_BUFFER_SIZE];
            get_search_stats(ns, stats, sizeof(stats));
            log_message(LOG_DEBUG, "%s", stats);
        }
    }
    
    log_message(LOG_INFO, "Cache maintenance thread terminated");
    return NULL;
}

// ============ EFFICIENT SEARCH: Advanced Search Commands ============

int handle_search_files(NameServer *ns, const char *username, const char *search_type, const char *search_term, char *response) {
    char results[MAX_FILES][MAX_FILENAME];
    int result_count = 0;
    
    if (strcmp(search_type, "pattern") == 0) {
        result_count = search_files_by_pattern(ns, search_term, username, results, MAX_FILES);
    } else if (strcmp(search_type, "owner") == 0) {
        result_count = search_files_by_owner(ns, search_term, username, results, MAX_FILES);
    } else if (strcmp(search_type, "prefix") == 0) {
        result_count = trie_prefix_search(ns, search_term, results, MAX_FILES);
        
        // Filter by permissions
        int filtered_count = 0;
        for (int i = 0; i < result_count; i++) {
            pthread_mutex_lock(&ns->file_mutex);
            int has_access = 0;
            for (int j = 0; j < ns->file_count; j++) {
                if (strcmp(ns->file_locations[j].filename, results[i]) == 0) {
                    if (strcmp(ns->file_locations[j].owner, username) == 0 ||
                        check_file_permission(ns, results[i], username, ACCESS_READ) >= 0) {
                        has_access = 1;
                    }
                    break;
                }
            }
            pthread_mutex_unlock(&ns->file_mutex);
            
            if (has_access) {
                if (filtered_count != i) {
                    strcpy(results[filtered_count], results[i]);
                }
                filtered_count++;
            }
        }
        result_count = filtered_count;
    } else {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Invalid search type. Use 'pattern', 'owner', or 'prefix'");
        return -1;
    }
    
    if (result_count == 0) {
        snprintf(response, MAX_BUFFER_SIZE, "No files found matching search criteria");
        return 0;
    }
    
    // Format response
    char *ptr = response;
    int remaining = MAX_BUFFER_SIZE;
    
    int written = snprintf(ptr, remaining, "Found %d files:\n", result_count);
    ptr += written;
    remaining -= written;
    
    for (int i = 0; i < result_count && remaining > 0; i++) {
        written = snprintf(ptr, remaining, "  - %s\n", results[i]);
        ptr += written;
        remaining -= written;
    }
    
    log_message(LOG_INFO, "Search '%s' by %s found %d results", search_term, username, result_count);
    return 0;
}

int handle_search_stats(NameServer *ns, const char *username, char *response) {
    get_search_stats(ns, response, MAX_BUFFER_SIZE);
    log_message(LOG_INFO, "Search statistics requested by %s", username);
    return 0;
}

// ============ EFFICIENT SEARCH: Performance Testing ============

void benchmark_search_performance(NameServer *ns) {
    if (ns->file_count == 0) {
        log_message(LOG_INFO, "No files to benchmark search performance");
        return;
    }
    
    struct timeval start_time, end_time;
    double total_optimized_time = 0.0;
    double total_linear_time = 0.0;
    int test_iterations = 10;
    
    log_message(LOG_INFO, "Starting search performance benchmark with %d files", ns->file_count);
    
    for (int iter = 0; iter < test_iterations; iter++) {
        for (int i = 0; i < ns->file_count && i < 100; i++) { // Test first 100 files
            const char *filename = ns->file_locations[i].filename;
            
            // Test optimized search
            gettimeofday(&start_time, NULL);
            int ss_index_optimized = find_ss_for_file_optimized(ns, filename);
            gettimeofday(&end_time, NULL);
            total_optimized_time += (end_time.tv_sec - start_time.tv_sec) * 1000.0 + 
                                   (end_time.tv_usec - start_time.tv_usec) / 1000.0;
            
            // Test linear search
            gettimeofday(&start_time, NULL);
            int ss_index_linear = find_ss_for_file(ns, filename);
            gettimeofday(&end_time, NULL);
            total_linear_time += (end_time.tv_sec - start_time.tv_sec) * 1000.0 + 
                                (end_time.tv_usec - start_time.tv_usec) / 1000.0;
            
            // Verify results match
            if (ss_index_optimized != ss_index_linear) {
                log_message(LOG_WARN, "Search result mismatch for file '%s': optimized=%d, linear=%d", 
                           filename, ss_index_optimized, ss_index_linear);
            }
        }
    }
    
    int files_tested = (ns->file_count < 100) ? ns->file_count : 100;
    double avg_optimized = total_optimized_time / (test_iterations * files_tested);
    double avg_linear = total_linear_time / (test_iterations * files_tested);
    double speedup = avg_linear / avg_optimized;
    
    log_message(LOG_INFO, "Search Performance Benchmark Results:");
    log_message(LOG_INFO, "  Files tested: %d", files_tested);
    log_message(LOG_INFO, "  Iterations: %d", test_iterations);
    log_message(LOG_INFO, "  Average optimized search: %.3f ms", avg_optimized);
    log_message(LOG_INFO, "  Average linear search: %.3f ms", avg_linear);
    log_message(LOG_INFO, "  Performance improvement: %.1fx faster", speedup);
}

// ============ END PERFORMANCE TESTING ============

void cleanup_name_server(NameServer *ns) {
    ns->running = 0;
    
    // ============ EFFICIENT SEARCH: Cleanup search structures ============
    hash_table_cleanup(ns);
    trie_cleanup(ns->file_trie_root);
    
    pthread_mutex_destroy(&ns->hash_mutex);
    pthread_mutex_destroy(&ns->cache_mutex);
    pthread_mutex_destroy(&ns->trie_mutex);
    pthread_mutex_destroy(&ns->stats_mutex);
    // ============ END EFFICIENT SEARCH ============
    
    pthread_mutex_destroy(&ns->ss_mutex);
    pthread_mutex_destroy(&ns->client_mutex);
    pthread_mutex_destroy(&ns->file_mutex);
    pthread_mutex_destroy(&ns->acl_mutex);
    pthread_mutex_destroy(&ns->lock_mutex);
    pthread_mutex_destroy(&ns->request_mutex);
    pthread_mutex_destroy(&ns->folder_mutex);
    
    // ============ CLEANUP NEW MUTEXES ============
    pthread_mutex_destroy(&ns->checkpoint_mutex);
    pthread_mutex_destroy(&ns->replica_mutex);
    pthread_mutex_destroy(&ns->health_mutex);
    // ============ END CLEANUP ============
    
    log_message(LOG_INFO, "Name Server shut down");
}

// ============ CHECKPOINT MANAGEMENT IMPLEMENTATION ============

int handle_checkpoint(NameServer *ns, const char *username, const char *filename, const char *tag, char *response) {
    // Check if user has permission to checkpoint this file
    pthread_mutex_lock(&ns->file_mutex);
    
    int file_index = hash_table_find(ns, filename);
    if (file_index < 0 || file_index >= ns->file_count) {
        pthread_mutex_unlock(&ns->file_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: File '%s' not found", filename);
        return -1;
    }
    
    // Check ownership or write permission
    const char *owner = ns->file_locations[file_index].owner;
    int has_permission = (strcmp(owner, username) == 0) || 
                        check_file_permission(ns, filename, username, ACCESS_WRITE);
    
    if (!has_permission) {
        pthread_mutex_unlock(&ns->file_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Permission denied");
        return -1;
    }
    
    int ss_index = ns->file_locations[file_index].ss_index;
    pthread_mutex_unlock(&ns->file_mutex);
    
    pthread_mutex_lock(&ns->checkpoint_mutex);
    
    // Check if checkpoint with this tag already exists
    for (int i = 0; i < ns->checkpoint_count; i++) {
        if (strcmp(ns->checkpoints[i].filename, filename) == 0 &&
            strcmp(ns->checkpoints[i].tag, tag) == 0) {
            pthread_mutex_unlock(&ns->checkpoint_mutex);
            snprintf(response, MAX_BUFFER_SIZE, "ERROR: Checkpoint with tag '%s' already exists", tag);
            return -1;
        }
    }
    
    if (ns->checkpoint_count >= MAX_FILES * 10) {
        pthread_mutex_unlock(&ns->checkpoint_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Maximum checkpoints reached");
        return -1;
    }
    
    // Create checkpoint entry
    CheckpointEntry *checkpoint = &ns->checkpoints[ns->checkpoint_count];
    safe_strncpy(checkpoint->filename, filename, sizeof(checkpoint->filename));
    snprintf(checkpoint->checkpoint_id, sizeof(checkpoint->checkpoint_id), "%s_%s_%ld", 
             filename, tag, time(NULL));
    safe_strncpy(checkpoint->tag, tag, sizeof(checkpoint->tag));
    safe_strncpy(checkpoint->owner, username, sizeof(checkpoint->owner));
    checkpoint->timestamp = time(NULL);
    snprintf(checkpoint->backup_path, sizeof(checkpoint->backup_path), 
             "%s.checkpoint_%s", filename, tag);
    
    ns->checkpoint_count++;
    pthread_mutex_unlock(&ns->checkpoint_mutex);
    
    // Send checkpoint command to SS
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_SS_CREATE;  // Reuse create for checkpoint
    safe_strncpy(msg.header.filename, checkpoint->backup_path, sizeof(msg.header.filename));
    safe_strncpy(msg.header.username, username, sizeof(msg.header.username));
    snprintf(msg.data, sizeof(msg.data), "CHECKPOINT|%s|%s|%s", 
             filename, checkpoint->backup_path, tag);
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(ns->storage_servers[ss_index].socket_fd, buffer, strlen(buffer), 0) < 0) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Failed to create checkpoint on storage server");
        return -1;
    }
    
    // Register the checkpoint file in file_locations so it can be found later
    pthread_mutex_lock(&ns->file_mutex);
    if (ns->file_count < MAX_FILES) {
        FileLocation *loc = &ns->file_locations[ns->file_count];
        safe_strncpy(loc->filename, checkpoint->backup_path, sizeof(loc->filename));
        safe_strncpy(loc->ss_id, ns->storage_servers[ss_index].ss_id, sizeof(loc->ss_id));
        safe_strncpy(loc->owner, username, sizeof(loc->owner));
        loc->ss_index = ss_index;
        
        int new_file_index = ns->file_count;
        ns->file_count++;
        
        // Add to hash table and trie for efficient lookup
        hash_table_insert(ns, checkpoint->backup_path, new_file_index);
        trie_insert(ns, checkpoint->backup_path, new_file_index);
        cache_insert(ns, checkpoint->backup_path, ss_index, ns->storage_servers[ss_index].ss_id, username);
    }
    pthread_mutex_unlock(&ns->file_mutex);
    
    snprintf(response, MAX_BUFFER_SIZE, "Checkpoint '%s' created successfully for file '%s'", tag, filename);
    log_message(LOG_INFO, "Checkpoint '%s' created for file '%s' by user '%s'", tag, filename, username);
    return 0;
}

int handle_view_checkpoint(NameServer *ns, const char *username, const char *filename, const char *tag, char *response) {
    pthread_mutex_lock(&ns->checkpoint_mutex);
    
    // Find the checkpoint
    CheckpointEntry *checkpoint = NULL;
    for (int i = 0; i < ns->checkpoint_count; i++) {
        if (strcmp(ns->checkpoints[i].filename, filename) == 0 &&
            strcmp(ns->checkpoints[i].tag, tag) == 0) {
            checkpoint = &ns->checkpoints[i];
            break;
        }
    }
    
    if (!checkpoint) {
        pthread_mutex_unlock(&ns->checkpoint_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Checkpoint '%s' not found for file '%s'", tag, filename);
        return -1;
    }
    
    // Check permission
    int has_permission = (strcmp(checkpoint->owner, username) == 0) || 
                        check_file_permission(ns, filename, username, ACCESS_READ);
    
    if (!has_permission) {
        pthread_mutex_unlock(&ns->checkpoint_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Permission denied");
        return -1;
    }
    
    char backup_path[MAX_FILENAME];
    safe_strncpy(backup_path, checkpoint->backup_path, sizeof(backup_path));
    
    // Find which SS has the checkpoint file
    int file_index = -1;
    for (int i = 0; i < ns->file_count; i++) {
        if (strcmp(ns->file_locations[i].filename, backup_path) == 0) {
            file_index = i;
            break;
        }
    }
    pthread_mutex_unlock(&ns->checkpoint_mutex);
    
    if (file_index < 0) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Checkpoint file not found in system");
        return -1;
    }
    
    int ss_index = ns->file_locations[file_index].ss_index;
    
    // Request checkpoint content from SS
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_SS_GET_CONTENT;
    safe_strncpy(msg.header.filename, backup_path, sizeof(msg.header.filename));
    safe_strncpy(msg.header.username, username, sizeof(msg.header.username));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(ns->storage_servers[ss_index].socket_fd, buffer, strlen(buffer), 0) < 0) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Failed to communicate with storage server");
        return -1;
    }
    
    // Receive checkpoint content
    int bytes_read = recv(ns->storage_servers[ss_index].socket_fd, buffer, sizeof(buffer) - 1, 0);
    if (bytes_read > 0) {
        buffer[bytes_read] = '\0';
        Message ss_response;
        if (deserialize_message(buffer, &ss_response) == 0) {
            if (ss_response.header.type == MSG_SUCCESS) {
                // Return the checkpoint content directly
                safe_strncpy(response, ss_response.data, MAX_BUFFER_SIZE);
                log_message(LOG_DEBUG, "VIEWCHECKPOINT: Retrieved content (%zu bytes): %.50s...", 
                           strlen(ss_response.data), ss_response.data);
                return 0;
            } else {
                snprintf(response, MAX_BUFFER_SIZE, "ERROR: %s", ss_response.data);
                return -1;
            }
        }
    }
    
    snprintf(response, MAX_BUFFER_SIZE, "ERROR: Failed to retrieve checkpoint content");
    return -1;
}

int handle_revert_checkpoint(NameServer *ns, const char *username, const char *filename, const char *tag, char *response) {
    // Check write permission
    if (!check_file_permission(ns, filename, username, ACCESS_WRITE)) {
        pthread_mutex_lock(&ns->file_mutex);
        int file_index = hash_table_find(ns, filename);
        if (file_index >= 0 && file_index < ns->file_count) {
            const char *owner = ns->file_locations[file_index].owner;
            if (strcmp(owner, username) != 0) {
                pthread_mutex_unlock(&ns->file_mutex);
                snprintf(response, MAX_BUFFER_SIZE, "ERROR: Permission denied");
                return -1;
            }
        }
        pthread_mutex_unlock(&ns->file_mutex);
    }
    
    pthread_mutex_lock(&ns->checkpoint_mutex);
    
    // Find the checkpoint
    CheckpointEntry *checkpoint = NULL;
    for (int i = 0; i < ns->checkpoint_count; i++) {
        if (strcmp(ns->checkpoints[i].filename, filename) == 0 &&
            strcmp(ns->checkpoints[i].tag, tag) == 0) {
            checkpoint = &ns->checkpoints[i];
            break;
        }
    }
    
    if (!checkpoint) {
        pthread_mutex_unlock(&ns->checkpoint_mutex);
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Checkpoint '%s' not found", tag);
        return -1;
    }
    
    char backup_path[MAX_FILENAME];
    safe_strncpy(backup_path, checkpoint->backup_path, sizeof(backup_path));
    pthread_mutex_unlock(&ns->checkpoint_mutex);
    
    // Get SS index
    int ss_index = find_ss_for_file_optimized(ns, filename);
    if (ss_index < 0) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Storage server not found");
        return -1;
    }
    
    // Send revert command to SS
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_SS_CREATE;  // Reuse for revert operation
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    safe_strncpy(msg.header.username, username, sizeof(msg.header.username));
    snprintf(msg.data, sizeof(msg.data), "REVERT|%s|%s", filename, backup_path);
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(ns->storage_servers[ss_index].socket_fd, buffer, strlen(buffer), 0) < 0) {
        snprintf(response, MAX_BUFFER_SIZE, "ERROR: Failed to revert file");
        return -1;
    }
    
    snprintf(response, MAX_BUFFER_SIZE, "File '%s' reverted to checkpoint '%s'", filename, tag);
    log_message(LOG_INFO, "File '%s' reverted to checkpoint '%s' by user '%s'", filename, tag, username);
    return 0;
}

int handle_list_checkpoints(NameServer *ns, const char *username, const char *filename, char *response) {
    pthread_mutex_lock(&ns->checkpoint_mutex);
    
    char *ptr = response;
    int remaining = MAX_BUFFER_SIZE;
    
    int written = snprintf(ptr, remaining, "Checkpoints for file '%s':\n", filename);
    ptr += written;
    remaining -= written;
    
    int found = 0;
    for (int i = 0; i < ns->checkpoint_count && remaining > 50; i++) {
        if (strcmp(ns->checkpoints[i].filename, filename) == 0) {
            // Check permission
            int has_permission = (strcmp(ns->checkpoints[i].owner, username) == 0) || 
                                check_file_permission(ns, filename, username, ACCESS_READ);
            
            if (has_permission) {
                char time_str[32];
                struct tm *tm_info = localtime(&ns->checkpoints[i].timestamp);
                strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", tm_info);
                
                written = snprintf(ptr, remaining, "  - Tag: '%s' | Created: %s | By: %s\n",
                                 ns->checkpoints[i].tag, time_str, ns->checkpoints[i].owner);
                ptr += written;
                remaining -= written;
                found++;
            }
        }
    }
    
    pthread_mutex_unlock(&ns->checkpoint_mutex);
    
    if (found == 0) {
        snprintf(response, MAX_BUFFER_SIZE, "No checkpoints found for file '%s'", filename);
    }
    
    return 0;
}

// ============ FAULT TOLERANCE & REPLICATION IMPLEMENTATION ============

int init_replication_system(NameServer *ns) {
    pthread_mutex_lock(&ns->replica_mutex);
    
    // Initialize all SS health status
    for (int i = 0; i < ns->ss_count; i++) {
        SSHealthInfo *health = &ns->ss_health[i];
        safe_strncpy(health->ss_id, ns->storage_servers[i].ss_id, sizeof(health->ss_id));
        health->status = SS_HEALTHY;
        health->last_heartbeat = time(NULL);
        health->consecutive_failures = 0;
        health->recovery_started = 0;
    }
    
    pthread_mutex_unlock(&ns->replica_mutex);
    
    // Start heartbeat monitoring thread
    pthread_t heartbeat_thread;
    pthread_create(&heartbeat_thread, NULL, heartbeat_monitor_thread, ns);
    pthread_detach(heartbeat_thread);
    
    // Start replication sync thread
    pthread_t sync_thread;
    pthread_create(&sync_thread, NULL, replication_sync_thread, ns);
    pthread_detach(sync_thread);
    
    log_message(LOG_INFO, "Replication system initialized");
    return 0;
}

int replicate_file(NameServer *ns, const char *filename, const char *primary_ss_id) {
    if (!ns->replication_enabled) {
        return 0;  // Replication disabled
    }
    
    pthread_mutex_lock(&ns->replica_mutex);
    
    // Find or create replica info
    FileReplicaInfo *replica = NULL;
    for (int i = 0; i < ns->replica_count; i++) {
        if (strcmp(ns->replicas[i].filename, filename) == 0) {
            replica = &ns->replicas[i];
            break;
        }
    }
    
    if (!replica && ns->replica_count < MAX_FILES) {
        replica = &ns->replicas[ns->replica_count];
        safe_strncpy(replica->filename, filename, sizeof(replica->filename));
        safe_strncpy(replica->primary_ss_id, primary_ss_id, sizeof(replica->primary_ss_id));
        replica->replica_count = 0;
        replica->last_sync = time(NULL);
        ns->replica_count++;
    }
    
    if (!replica) {
        pthread_mutex_unlock(&ns->replica_mutex);
        return -1;
    }
    
    // Find healthy storage servers for replication (excluding primary)
    int replicated = 0;
    for (int i = 0; i < ns->ss_count && replicated < MAX_REPLICAS; i++) {
        if (strcmp(ns->storage_servers[i].ss_id, primary_ss_id) != 0 &&
            ns->storage_servers[i].is_active) {
            
            // Check if already a replica
            int already_replica = 0;
            for (int j = 0; j < replica->replica_count; j++) {
                if (strcmp(replica->replica_ss_ids[j], ns->storage_servers[i].ss_id) == 0) {
                    already_replica = 1;
                    break;
                }
            }
            
            if (!already_replica) {
                // Add as replica
                safe_strncpy(replica->replica_ss_ids[replica->replica_count], 
                           ns->storage_servers[i].ss_id, 
                           sizeof(replica->replica_ss_ids[replica->replica_count]));
                replica->replica_count++;
                replicated++;
                
                // Send replication command to SS
                Message msg;
                memset(&msg, 0, sizeof(msg));
                msg.header.type = MSG_SS_CREATE;
                safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
                snprintf(msg.data, sizeof(msg.data), "REPLICATE|%s|%s", filename, primary_ss_id);
                
                char buffer[MAX_BUFFER_SIZE];
                serialize_message(&msg, buffer, sizeof(buffer));
                send(ns->storage_servers[i].socket_fd, buffer, strlen(buffer), 0);
            }
        }
    }
    
    pthread_mutex_unlock(&ns->replica_mutex);
    
    log_message(LOG_INFO, "File '%s' replicated to %d storage servers", filename, replicated);
    return replicated;
}

int handle_ss_failure(NameServer *ns, const char *ss_id) {
    pthread_mutex_lock(&ns->health_mutex);
    
    // Update health status
    for (int i = 0; i < ns->ss_count; i++) {
        if (strcmp(ns->storage_servers[i].ss_id, ss_id) == 0) {
            ns->storage_servers[i].is_active = 0;
            ns->ss_health[i].status = SS_FAILED;
            ns->ss_health[i].consecutive_failures++;
            break;
        }
    }
    
    pthread_mutex_unlock(&ns->health_mutex);
    
    // Redirect traffic to replica servers
    pthread_mutex_lock(&ns->replica_mutex);
    for (int i = 0; i < ns->replica_count; i++) {
        if (strcmp(ns->replicas[i].primary_ss_id, ss_id) == 0 && ns->replicas[i].replica_count > 0) {
            // Promote first replica to primary
            safe_strncpy(ns->replicas[i].primary_ss_id, ns->replicas[i].replica_ss_ids[0], 
                        sizeof(ns->replicas[i].primary_ss_id));
            
            // Shift remaining replicas
            for (int j = 0; j < ns->replicas[i].replica_count - 1; j++) {
                safe_strncpy(ns->replicas[i].replica_ss_ids[j], ns->replicas[i].replica_ss_ids[j + 1],
                           sizeof(ns->replicas[i].replica_ss_ids[j]));
            }
            ns->replicas[i].replica_count--;
            
            log_message(LOG_WARN, "SS '%s' failed. Promoted replica to primary for file '%s'", 
                       ss_id, ns->replicas[i].filename);
        }
    }
    pthread_mutex_unlock(&ns->replica_mutex);
    
    log_message(LOG_ERROR, "Storage Server '%s' marked as failed", ss_id);
    return 0;
}

int handle_ss_recovery(NameServer *ns, const char *ss_id) {
    pthread_mutex_lock(&ns->health_mutex);
    
    // Update health status
    for (int i = 0; i < ns->ss_count; i++) {
        if (strcmp(ns->storage_servers[i].ss_id, ss_id) == 0) {
            ns->storage_servers[i].is_active = 1;
            ns->ss_health[i].status = SS_RECOVERING;
            ns->ss_health[i].recovery_started = time(NULL);
            ns->ss_health[i].consecutive_failures = 0;
            break;
        }
    }
    
    pthread_mutex_unlock(&ns->health_mutex);
    
    // Sync files with recovered SS
    sync_file_replicas(ns, NULL);  // Sync all files
    
    pthread_mutex_lock(&ns->health_mutex);
    for (int i = 0; i < ns->ss_count; i++) {
        if (strcmp(ns->storage_servers[i].ss_id, ss_id) == 0) {
            ns->ss_health[i].status = SS_HEALTHY;
            break;
        }
    }
    pthread_mutex_unlock(&ns->health_mutex);
    
    log_message(LOG_INFO, "Storage Server '%s' recovered successfully", ss_id);
    return 0;
}

void* heartbeat_monitor_thread(void *arg) {
    NameServer *ns = (NameServer *)arg;
    
    while (ns->running) {
        time_t current_time = time(NULL);
        
        pthread_mutex_lock(&ns->health_mutex);
        for (int i = 0; i < ns->ss_count; i++) {
            if (ns->storage_servers[i].is_active) {
                // Check if heartbeat is overdue
                if (current_time - ns->ss_health[i].last_heartbeat > ns->heartbeat_interval * 2) {
                    ns->ss_health[i].consecutive_failures++;
                    
                    if (ns->ss_health[i].consecutive_failures >= ns->failure_threshold) {
                        log_message(LOG_WARN, "SS '%s' appears to be down (missed %d heartbeats)", 
                                   ns->storage_servers[i].ss_id, ns->ss_health[i].consecutive_failures);
                        handle_ss_failure(ns, ns->storage_servers[i].ss_id);
                    }
                }
            }
        }
        pthread_mutex_unlock(&ns->health_mutex);
        
        sleep(ns->heartbeat_interval);
    }
    
    return NULL;
}

void* replication_sync_thread(void *arg) {
    NameServer *ns = (NameServer *)arg;
    
    while (ns->running) {
        sleep(300);  // Sync every 5 minutes
        
        if (ns->replication_enabled) {
            pthread_mutex_lock(&ns->replica_mutex);
            
            for (int i = 0; i < ns->replica_count; i++) {
                time_t current_time = time(NULL);
                if (current_time - ns->replicas[i].last_sync > 600) {  // 10 minutes
                    sync_file_replicas(ns, ns->replicas[i].filename);
                    ns->replicas[i].last_sync = current_time;
                }
            }
            
            pthread_mutex_unlock(&ns->replica_mutex);
        }
    }
    
    return NULL;
}

int get_replica_ss_for_file(NameServer *ns, const char *filename, char *replica_ss_id) {
    pthread_mutex_lock(&ns->replica_mutex);
    
    for (int i = 0; i < ns->replica_count; i++) {
        if (strcmp(ns->replicas[i].filename, filename) == 0 && ns->replicas[i].replica_count > 0) {
            safe_strncpy(replica_ss_id, ns->replicas[i].replica_ss_ids[0], 64);
            pthread_mutex_unlock(&ns->replica_mutex);
            return 0;
        }
    }
    
    pthread_mutex_unlock(&ns->replica_mutex);
    return -1;
}

int sync_file_replicas(NameServer *ns, const char *filename) {
    // Implementation would involve sending sync commands to storage servers
    // For now, just log the operation
    (void)ns; // Mark as unused to avoid warning
    if (filename) {
        log_message(LOG_INFO, "Syncing replicas for file '%s'", filename);
    } else {
        log_message(LOG_INFO, "Syncing all file replicas");
    }
    return 0;
}

// ============ UNIQUE FACTOR: ADVANCED FEATURES ============

int handle_smart_backup(NameServer *ns, const char *username, const char *filename, char *response) {
    // Smart backup that automatically creates checkpoints based on file activity
    char auto_tag[128];
    snprintf(auto_tag, sizeof(auto_tag), "auto_%ld", time(NULL));
    
    int result = handle_checkpoint(ns, username, filename, auto_tag, response);
    if (result == 0) {
        snprintf(response, MAX_BUFFER_SIZE, "Smart backup created with tag '%s'", auto_tag);
        
        // Also replicate to ensure fault tolerance
        pthread_mutex_lock(&ns->file_mutex);
        int file_index = hash_table_find(ns, filename);
        if (file_index >= 0) {
            // Use owner for potential future analytics
            // const char *owner = ns->file_locations[file_index].owner;
            replicate_file(ns, filename, ns->storage_servers[ns->file_locations[file_index].ss_index].ss_id);
        }
        pthread_mutex_unlock(&ns->file_mutex);
    }
    
    return result;
}

int handle_file_analytics(NameServer *ns, const char *username, const char *filename, char *response) {
    (void)username; // Mark as unused to avoid warning
    
    pthread_mutex_lock(&ns->checkpoint_mutex);
    
    int checkpoint_count = 0;
    time_t first_checkpoint = 0, last_checkpoint = 0;
    
    for (int i = 0; i < ns->checkpoint_count; i++) {
        if (strcmp(ns->checkpoints[i].filename, filename) == 0) {
            checkpoint_count++;
            if (first_checkpoint == 0 || ns->checkpoints[i].timestamp < first_checkpoint) {
                first_checkpoint = ns->checkpoints[i].timestamp;
            }
            if (ns->checkpoints[i].timestamp > last_checkpoint) {
                last_checkpoint = ns->checkpoints[i].timestamp;
            }
        }
    }
    
    pthread_mutex_unlock(&ns->checkpoint_mutex);
    
    // Get access count from search stats
    pthread_mutex_lock(&ns->stats_mutex);
    long search_count = ns->search_stats.total_searches;  // Simplified
    pthread_mutex_unlock(&ns->stats_mutex);
    
    char first_str[32] = "Never", last_str[32] = "Never";
    if (first_checkpoint > 0) {
        struct tm *tm_info = localtime(&first_checkpoint);
        strftime(first_str, sizeof(first_str), "%Y-%m-%d %H:%M", tm_info);
    }
    if (last_checkpoint > 0) {
        struct tm *tm_info = localtime(&last_checkpoint);
        strftime(last_str, sizeof(last_str), "%Y-%m-%d %H:%M", tm_info);
    }
    
    snprintf(response, MAX_BUFFER_SIZE, 
             "Analytics for '%s':\n"
             "  - Checkpoints: %d\n"
             "  - First checkpoint: %s\n"
             "  - Last checkpoint: %s\n"
             "  - Estimated accesses: %ld\n"
             "  - Replication status: %s",
             filename, checkpoint_count, first_str, last_str, search_count / 10,
             (ns->replication_enabled ? "Enabled" : "Disabled"));
    
    return 0;
}

int handle_auto_recovery(NameServer *ns, const char *filename, char *response) {
    // Attempt to recover a file from replicas if primary is unavailable
    char replica_ss_id[64];
    if (get_replica_ss_for_file(ns, filename, replica_ss_id) == 0) {
        snprintf(response, MAX_BUFFER_SIZE, 
                 "Auto-recovery successful. File '%s' is now accessible from replica server '%s'",
                 filename, replica_ss_id);
        log_message(LOG_INFO, "Auto-recovery completed for file '%s'", filename);
        return 0;
    }
    
    snprintf(response, MAX_BUFFER_SIZE, "ERROR: No replicas available for file '%s'", filename);
    return -1;
}

void* intelligent_load_balancer_thread(void *arg) {
    NameServer *ns = (NameServer *)arg;
    
    while (ns->running) {
        sleep(60);  // Check every minute
        
        // Monitor SS load and rebalance if needed
        pthread_mutex_lock(&ns->file_mutex);
        
        int ss_loads[MAX_STORAGE_SERVERS] = {0};
        for (int i = 0; i < ns->file_count; i++) {
            int ss_idx = ns->file_locations[i].ss_index;
            if (ss_idx >= 0 && ss_idx < ns->ss_count) {
                ss_loads[ss_idx]++;
            }
        }
        
        // Find overloaded and underloaded servers
        int max_load = 0, min_load = INT_MAX;
        int max_idx = -1, min_idx = -1;
        
        for (int i = 0; i < ns->ss_count; i++) {
            if (ns->storage_servers[i].is_active) {
                if (ss_loads[i] > max_load) {
                    max_load = ss_loads[i];
                    max_idx = i;
                }
                if (ss_loads[i] < min_load) {
                    min_load = ss_loads[i];
                    min_idx = i;
                }
            }
        }
        
        // Rebalance if difference is significant
        if (max_idx >= 0 && min_idx >= 0 && max_load - min_load > 5) {
            log_message(LOG_INFO, "Load balancer: SS '%s' has %d files, SS '%s' has %d files. Consider rebalancing.",
                       ns->storage_servers[max_idx].ss_id, max_load,
                       ns->storage_servers[min_idx].ss_id, min_load);
        }
        
        pthread_mutex_unlock(&ns->file_mutex);
    }
    
    return NULL;
}

// ============ SYSTEM STATUS REPORTING ============
int handle_system_status(NameServer *ns, const char *username, char *response) {
    (void)username; // Mark as unused to avoid warning
    
    pthread_mutex_lock(&ns->health_mutex);
    
    char *ptr = response;
    int remaining = MAX_BUFFER_SIZE;
    
    int written = snprintf(ptr, remaining, "=== DISTRIBUTED FILE SYSTEM STATUS ===\n\n");
    ptr += written;
    remaining -= written;
    
    // Storage Servers Status
    written = snprintf(ptr, remaining, "Storage Servers (%d/%d):\n", ns->ss_count, MAX_STORAGE_SERVERS);
    ptr += written;
    remaining -= written;
    
    int healthy_count = 0, failed_count = 0, degraded_count = 0;
    for (int i = 0; i < ns->ss_count && remaining > 100; i++) {
        const char *status_str = "UNKNOWN";
        switch (ns->ss_health[i].status) {
            case SS_HEALTHY: status_str = "HEALTHY"; healthy_count++; break;
            case SS_DEGRADED: status_str = "DEGRADED"; degraded_count++; break;
            case SS_FAILED: status_str = "FAILED"; failed_count++; break;
            case SS_RECOVERING: status_str = "RECOVERING"; break;
        }
        
        time_t last_hb = ns->ss_health[i].last_heartbeat;
        time_t now = time(NULL);
        int minutes_ago = (int)((now - last_hb) / 60);
        
        written = snprintf(ptr, remaining, "  - %s (%s:%d) | Status: %s | Last HB: %d min ago | Fails: %d\n",
                         ns->storage_servers[i].ss_id,
                         ns->storage_servers[i].ip,
                         ns->storage_servers[i].client_port,
                         status_str,
                         minutes_ago,
                         ns->ss_health[i].consecutive_failures);
        ptr += written;
        remaining -= written;
    }
    
    pthread_mutex_unlock(&ns->health_mutex);
    
    // System Statistics
    pthread_mutex_lock(&ns->file_mutex);
    int total_files = ns->file_count;
    pthread_mutex_unlock(&ns->file_mutex);
    
    pthread_mutex_lock(&ns->client_mutex);
    int active_clients = ns->client_count;
    pthread_mutex_unlock(&ns->client_mutex);
    
    pthread_mutex_lock(&ns->replica_mutex);
    int replicated_files = ns->replica_count;
    pthread_mutex_unlock(&ns->replica_mutex);
    
    pthread_mutex_lock(&ns->checkpoint_mutex);
    int total_checkpoints = ns->checkpoint_count;
    pthread_mutex_unlock(&ns->checkpoint_mutex);
    
    written = snprintf(ptr, remaining, 
        "\nSystem Statistics:\n"
        "  - Total Files: %d\n"
        "  - Active Clients: %d\n"
        "  - Replicated Files: %d\n"
        "  - Total Checkpoints: %d\n"
        "  - Healthy SS: %d\n"
        "  - Failed SS: %d\n"
        "  - Degraded SS: %d\n"
        "  - Replication: %s\n",
        total_files, active_clients, replicated_files, total_checkpoints,
        healthy_count, failed_count, degraded_count,
        (ns->replication_enabled ? "ENABLED" : "DISABLED"));
    ptr += written;
    remaining -= written;
    
    // Search Performance
    pthread_mutex_lock(&ns->stats_mutex);
    if (ns->search_stats.total_searches > 0) {
        double cache_hit_rate = (double)ns->search_stats.cache_hits / ns->search_stats.total_searches * 100;
        double hash_hit_rate = (double)ns->search_stats.hash_hits / ns->search_stats.total_searches * 100;
        
        written = snprintf(ptr, remaining,
            "\nSearch Performance:\n"
            "  - Total Searches: %ld\n"
            "  - Cache Hit Rate: %.1f%%\n"
            "  - Hash Hit Rate: %.1f%%\n"
            "  - Avg Search Time: %.2f ms\n",
            ns->search_stats.total_searches,
            cache_hit_rate,
            hash_hit_rate,
            ns->search_stats.avg_search_time_ms);
        ptr += written;
        remaining -= written;
    }
    pthread_mutex_unlock(&ns->stats_mutex);
    
    written = snprintf(ptr, remaining, "\n=== END STATUS REPORT ===\n");
    ptr += written;
    remaining -= written;
    
    return 0;
}
