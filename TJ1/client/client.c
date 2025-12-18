#include "client.h"
#include "../common/utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <errno.h>
#include<ctype.h>

// ==================== TUI: ANSI Color Codes ====================
#define COLOR_RESET   "\033[0m"
#define COLOR_BOLD    "\033[1m"
#define COLOR_DIM     "\033[2m"
#define COLOR_CYAN    "\033[36m"
#define COLOR_GREEN   "\033[32m"
#define COLOR_YELLOW  "\033[33m"
#define COLOR_BLUE    "\033[34m"
#define COLOR_MAGENTA "\033[35m"
#define COLOR_RED     "\033[31m"
#define COLOR_WHITE   "\033[37m"
#define BG_BLUE       "\033[44m"
#define BG_CYAN       "\033[46m"



void init_client(Client *client) {
    memset(client, 0, sizeof(Client));
    client->nm_socket = -1;
}

int connect_to_nm(Client *client, const char *nm_ip, int nm_port) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        printf("ERROR: Failed to create socket: %s\n", strerror(errno));
        return -1;
    }
    
    struct sockaddr_in nm_addr;
    nm_addr.sin_family = AF_INET;
    nm_addr.sin_port = htons(nm_port);
    
    if (inet_pton(AF_INET, nm_ip, &nm_addr.sin_addr) <= 0) {
        printf("ERROR: Invalid Name Server address\n");
        close(sock);
        return -1;
    }
    
    if (connect(sock, (struct sockaddr *)&nm_addr, sizeof(nm_addr)) < 0) {
        printf("ERROR: Failed to connect to Name Server at %s:%d\n", nm_ip, nm_port);
        printf("       %s\n", strerror(errno));
        close(sock);
        return -1;
    }
    
    client->nm_socket = sock;
    safe_strncpy(client->nm_ip, nm_ip, sizeof(client->nm_ip));
    client->nm_port = nm_port;
    
    return 0;
}

int register_with_nm(Client *client, const char *username) {
    safe_strncpy(client->username, username, sizeof(client->username));
    
    // CRITICAL FIX: Get actual local IP address instead of hardcoded 127.0.0.1
    // Use the socket connection to determine our IP
    struct sockaddr_in local_addr;
    socklen_t addr_len = sizeof(local_addr);
    if (getsockname(client->nm_socket, (struct sockaddr *)&local_addr, &addr_len) == 0) {
        inet_ntop(AF_INET, &local_addr.sin_addr, client->ip, sizeof(client->ip));
    } else {
        // Fallback to 127.0.0.1 if we can't determine IP
        safe_strncpy(client->ip, "127.0.0.1", sizeof(client->ip));
    }
    
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_CLIENT_REGISTER;
    snprintf(msg.data, sizeof(msg.data), "%s|%s", username, client->ip);
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send registration\n");
        return -1;
    }
    
    // Wait for response
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "client registration");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) 
    {
        if (response.header.type == MSG_SUCCESS) 
        {
            printf("%s\n\n", response.data);
            return 0;
        }
    }
    
    printf("ERROR: Registration failed\n");
    return -1;
}

// Helper function to check Name Server connection
void check_nm_connection(int bytes_read, const char *operation) {
    if (bytes_read <= 0) {
        if (bytes_read == 0) {
            printf("\nERROR: Name Server disconnected during %s. System is down. Exiting...\n", operation);
        } else {
            printf("\nERROR: Lost connection to Name Server during %s. System is down. Exiting...\n", operation);
        }
        exit(1);
    }
}



int cmd_create(Client *client, const char *filename) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_CREATE_FILE;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send create request\n");
        return -1;
    }
    
    // Wait for response
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "CREATE");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        printf("%s\n", response.data);
        return 0;
    }
    
    return -1;
}

int cmd_view(Client *client, const char *flags) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_VIEW_FILES;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.data, flags, sizeof(msg.data));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send view request\n");
        return -1;
    }
    
    // Wait for response
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "VIEW");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        printf("%s", response.data);
        return 0;
    }
    
    return -1;
}

int cmd_read(Client *client, const char *filename) {
    // Request SS address from NM
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_READ_FILE;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send read request\n");
        return -1;
    }
    
    // Get SS address
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "READ");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) != 0) {
        printf("ERROR: Invalid response\n");
        return -1;
    }
    
    if (response.header.type == MSG_ERROR) {
        printf("ERROR: %s\n", response.data);
        return -1;
    }
    
    if (response.header.type != MSG_SS_ADDRESS) {
        printf("ERROR: Unexpected response type\n");
        return -1;
    }
    
    // Parse SS address
    char ss_ip[MAX_IP];
    int ss_port;
    char ss_id[64];
    sscanf(response.data, "%[^|]|%d|%s", ss_ip, &ss_port, ss_id);
    
    printf("Connecting to Storage Server %s at %s:%d...\n", ss_id, ss_ip, ss_port);
    
    // Connect to SS
    int ss_socket = connect_to_ss(ss_ip, ss_port);
    if (ss_socket < 0) {
        printf("ERROR: Failed to connect to Storage Server\n");
        return -1;
    }
    
    // Request file content from SS
    char content[MAX_BUFFER_SIZE];
    int result = read_from_ss(ss_socket, filename, content, sizeof(content));
    close(ss_socket);
    
    if (result == 0) {
        printf("\n--- File Content: %s ---\n", filename);
        printf("%s\n", content);
        printf("--- End of File ---\n");
    }
    
    return result;
}

int cmd_delete(Client *client, const char *filename) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_DELETE_FILE;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send delete request\n");
        return -1;
    }
    
    // Wait for response
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "DELETE");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        printf("%s\n", response.data);
        return 0;
    }
    
    return -1;
}

// ==================== SS Connection Helpers ====================

int connect_to_ss(const char *ss_ip, int ss_port) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        printf("ERROR: Failed to create socket: %s\n", strerror(errno));
        return -1;
    }
    
    struct sockaddr_in ss_addr;
    ss_addr.sin_family = AF_INET;
    ss_addr.sin_port = htons(ss_port);
    
    if (inet_pton(AF_INET, ss_ip, &ss_addr.sin_addr) <= 0) {
        printf("ERROR: Invalid IP address format: %s\n", ss_ip);
        close(sock);
        return -1;
    }
    
    printf("[DEBUG] Attempting to connect to %s:%d...\n", ss_ip, ss_port);
    
    if (connect(sock, (struct sockaddr *)&ss_addr, sizeof(ss_addr)) < 0) {
        printf("ERROR: Connection failed to %s:%d - %s\n", ss_ip, ss_port, strerror(errno));
        printf("       Make sure Storage Server is running and firewall allows connections\n");
        close(sock);
        return -1;
    }
    
    printf("[DEBUG] Successfully connected to %s:%d\n", ss_ip, ss_port);
    return sock;
}

int read_from_ss(int ss_socket, const char *filename, char *content, int max_size) {
    // Send READ request to SS
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_CLIENT_READ;
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(ss_socket, buffer, strlen(buffer), 0) < 0) {
        return -1;
    }
    
    // Receive response (should be a serialized message)
    int bytes_read = recv(ss_socket, buffer, sizeof(buffer) - 1, 0);
    if (bytes_read <= 0) {
        return -1;
    }
    
    buffer[bytes_read] = '\0';
    
    // Deserialize the response
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        // Extract content from response.data
        safe_strncpy(content, response.data, max_size);
        return 0;
    }
    
    return -1;
}



int cmd_write(Client *client, const char *filename, int sentence_index) {
    printf("Write mode: Enter word modifications (format: <word_index> <content>)\n");
    printf("Enter 'ETIRW' to commit changes\n\n");
    
    // Get SS address first
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_WRITE_FILE;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    snprintf(msg.data, sizeof(msg.data), "%d", sentence_index);
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send write request\n");
        return -1;
    }
    
    // Get SS address
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "WRITE");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) != 0 || response.header.type == MSG_ERROR) {
        printf("ERROR: %s\n", response.data);
        return -1;
    }
    
    // Parse SS address
    char ss_ip[MAX_IP];
    int ss_port;
    char ss_id[64];
    sscanf(response.data, "%[^|]|%d|%s", ss_ip, &ss_port, ss_id);
    
    // Connect to SS for write operations
    int ss_socket = connect_to_ss(ss_ip, ss_port);
    if (ss_socket < 0) {
        printf("ERROR: Failed to connect to Storage Server\n");
        return -1;
    }
    
    // Interactive write loop
    char input[1024];
    while (1) {
        printf("Client: ");
        if (fgets(input, sizeof(input), stdin) == NULL) {
            break;
        }
        
        // Remove newline
        input[strcspn(input, "\n")] = 0;
        
        if (strcmp(input, "ETIRW") == 0) {
            // Commit write
            Message commit_msg;
            memset(&commit_msg, 0, sizeof(commit_msg));
            commit_msg.header.type = MSG_STOP_PACKET;
            safe_strncpy(commit_msg.header.filename, filename, sizeof(commit_msg.header.filename));
            safe_strncpy(commit_msg.header.username, client->username, sizeof(commit_msg.header.username));
            safe_strncpy(commit_msg.data, "COMMIT", sizeof(commit_msg.data));
            
            serialize_message(&commit_msg, buffer, sizeof(buffer));
            send(ss_socket, buffer, strlen(buffer), 0);
            
            // Wait for confirmation
            bytes_read = recv(ss_socket, buffer, sizeof(buffer) - 1, 0);
            if (bytes_read > 0) {
                buffer[bytes_read] = '\0';
                printf("Write Successful!\n");
            }
            break;
        }
        
        // Parse word_index and content
        int word_index;
        char content[MAX_CONTENT];
        memset(content, 0, sizeof(content));
        
        // Try to parse word_index first
        int matches = sscanf(input, "%d %[^\n]", &word_index, content);
        
        // Handle case where user enters just "word_index " (with trailing space but no content)
        if (matches == 1) {
            // Check if there's a space after the number
            char *space_pos = strchr(input, ' ');
            if (space_pos != NULL) {
                // There's a space, so content is empty/space
                content[0] = ' ';
                content[1] = '\0';
                matches = 2;  // Treat as valid
            }
        }
        
        if (matches >= 1) {
            // Send write command to SS
            Message write_msg;
            memset(&write_msg, 0, sizeof(write_msg));
            write_msg.header.type = MSG_CLIENT_WRITE;
            safe_strncpy(write_msg.header.filename, filename, sizeof(write_msg.header.filename));
            safe_strncpy(write_msg.header.username, client->username, sizeof(write_msg.header.username));
            snprintf(write_msg.data, sizeof(write_msg.data), "%d|%d|%s", 
                    sentence_index, word_index, content);
            
            serialize_message(&write_msg, buffer, sizeof(buffer));
            send(ss_socket, buffer, strlen(buffer), 0);
            
            // Wait for ACK or ERROR
            bytes_read = recv(ss_socket, buffer, sizeof(buffer) - 1, 0);
            if (bytes_read > 0) {
                buffer[bytes_read] = '\0';
                Message ack_msg;
                if (deserialize_message(buffer, &ack_msg) == 0 && ack_msg.header.type == MSG_ERROR) {
                    printf("ERROR: %s\n", ack_msg.data);
                }
            }
            // Continue to next modification
        } else {
            printf("Invalid format. Use: <word_index> <content>\n");
        }
    }
    
    close(ss_socket);
    return 0;
}

int cmd_undo(Client *client, const char *filename) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_UNDO_FILE;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send undo request\n");
        return -1;
    }
    
    // Wait for response
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "UNDO");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        printf("%s\n", response.data);
        return 0;
    }
    
    return -1;
}

int cmd_info(Client *client, const char *filename) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_INFO_FILE;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send info request\n");
        return -1;
    }
    
    // Wait for response
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "INFO");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        // printf("\n--- File Information: %s ---\n", filename);
        printf("%s\n", response.data);
        return 0;
    }
    
    return -1;
}

int cmd_stream(Client *client, const char *filename) {
    // Similar to READ but word-by-word with delay
    // Get SS address
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_STREAM_FILE;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send stream request\n");
        return -1;
    }
    
    // Get SS address
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "STREAM");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) != 0 || response.header.type == MSG_ERROR) {
        printf("ERROR: %s\n", response.data);
        return -1;
    }
    
    // Parse SS address
    char ss_ip[MAX_IP];
    int ss_port;
    char ss_id[64];
    sscanf(response.data, "%[^|]|%d|%s", ss_ip, &ss_port, ss_id);
    
    // Connect and stream
    int ss_socket = connect_to_ss(ss_ip, ss_port);
    if (ss_socket < 0) {
        printf("ERROR: Failed to connect to Storage Server\n");
        return -1;
    }
    
    // Send STREAM request
    Message stream_msg;
    memset(&stream_msg, 0, sizeof(stream_msg));
    stream_msg.header.type = MSG_CLIENT_STREAM;
    safe_strncpy(stream_msg.header.filename, filename, sizeof(stream_msg.header.filename));
    
    serialize_message(&stream_msg, buffer, sizeof(buffer));
    send(ss_socket, buffer, strlen(buffer), 0);
    
    printf("\n--- Streaming: %s ---\n", filename);
    
    // Buffer for accumulating partial messages
    char accumulated[MAX_BUFFER_SIZE * 4] = "";
    int accumulated_len = 0;
    
    // Receive and display word by word
    while (1) {
        // Read more data from socket
        char temp_buffer[MAX_BUFFER_SIZE];
        memset(temp_buffer, 0, sizeof(temp_buffer));
        
        bytes_read = recv(ss_socket, temp_buffer, sizeof(temp_buffer) - 1, 0);
        if (bytes_read <= 0) {
            printf("\nERROR: Storage server disconnected during streaming\n");
            break;
        }
        
        temp_buffer[bytes_read] = '\0';
        
        // Append to accumulated buffer
        if (accumulated_len + bytes_read < sizeof(accumulated)) {
            memcpy(accumulated + accumulated_len, temp_buffer, bytes_read);
            accumulated_len += bytes_read;
            accumulated[accumulated_len] = '\0';
        }
        
        // Process all complete messages in the accumulated buffer
        while (accumulated_len > 0) {
            // Parse the header to find message boundaries
            // Message format: TYPE|LENGTH|USERNAME|FILENAME|DATA
            // Find where data starts (after 4th pipe)
            
            int pipe_count = 0;
            int data_start_idx = -1;
            for (int i = 0; i < accumulated_len && pipe_count < 4; i++) {
                if (accumulated[i] == '|') {
                    pipe_count++;
                    if (pipe_count == 4) {
                        data_start_idx = i + 1;
                        break;
                    }
                }
            }
            
            // Need at least 4 pipes to have a complete message header
            if (pipe_count < 4 || data_start_idx < 0) {
                // Incomplete message, wait for more data
                break;
            }
            
            // Find the end of current message by looking for next message start
            // Next message starts with a digit (message type)
            int msg_end_idx = accumulated_len; // Default to end of buffer
            
            for (int i = data_start_idx; i < accumulated_len; i++) {
                // Look for pattern: digit after potential data end
                // Message types are numbers, so next message starts with digit
                if (i > data_start_idx && accumulated[i] >= '0' && accumulated[i] <= '9') {
                    // Check if this looks like a message type (check for | after digits)
                    int j = i;
                    while (j < accumulated_len && accumulated[j] >= '0' && accumulated[j] <= '9') {
                        j++;
                    }
                    if (j < accumulated_len && accumulated[j] == '|') {
                        // This is the start of next message
                        msg_end_idx = i;
                        break;
                    }
                }
            }
            
            // Extract just this message for parsing
            char single_msg[MAX_BUFFER_SIZE];
            int single_msg_len = msg_end_idx;
            if (single_msg_len >= sizeof(single_msg)) {
                single_msg_len = sizeof(single_msg) - 1;
            }
            memcpy(single_msg, accumulated, single_msg_len);
            single_msg[single_msg_len] = '\0';
            
            // Parse this single message
            Message word_msg;
            memset(&word_msg, 0, sizeof(word_msg));
            
            if (deserialize_message(single_msg, &word_msg) != 0) {
                // Deserialization failed - skip this byte and try again
                memmove(accumulated, accumulated + 1, accumulated_len - 1);
                accumulated_len--;
                accumulated[accumulated_len] = '\0';
                continue;
            }
            
            // Handle the message
            if (word_msg.header.type == MSG_STOP_PACKET) {
                goto stream_end;
            }
            
            if (word_msg.header.type == MSG_DATA_PACKET) {
                printf("%s", word_msg.data);
                fflush(stdout);
            } else if (word_msg.header.type == MSG_ERROR) {
                printf("\nERROR: %s\n", word_msg.data);
                goto stream_end;
            }
            
            // Remove processed message from buffer
            accumulated_len -= msg_end_idx;
            if (accumulated_len > 0) {
                memmove(accumulated, accumulated + msg_end_idx, accumulated_len);
                accumulated[accumulated_len] = '\0';
            } else {
                accumulated[0] = '\0';
                break;
            }
        }
    }
    
stream_end:
    printf("\n--- End of Stream ---\n");
    close(ss_socket);
    return 0;
}

int cmd_list_users(Client *client) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_LIST_USERS;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send list users request\n");
        return -1;
    }
    
    // Wait for response
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "LIST_USERS");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        printf("\n--- Registered Users ---\n");
        printf("%s", response.data);
        return 0;
    }
    
    return -1;
}

int cmd_add_access(Client *client, const char *filename, const char *username, const char *permission) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_ADDACCESS;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    snprintf(msg.data, sizeof(msg.data), "%s|%s", username, permission);
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send add access request\n");
        return -1;
    }
    
    // Wait for response
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "ADD_ACCESS");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        printf("%s\n", response.data);
        return 0;
    }
    
    return -1;
}

int cmd_remove_access(Client *client, const char *filename, const char *username) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_REMACCESS;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    safe_strncpy(msg.data, username, sizeof(msg.data));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send remove access request\n");
        return -1;
    }
    
    // Wait for response
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "REMOVE_ACCESS");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        printf("%s\n", response.data);
        return 0;
    }
    
    return -1;
}

int cmd_exec(Client *client, const char *filename) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_EXEC_FILE;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send exec request\n");
        return -1;
    }
    
    // Wait for response (output of commands)
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "EXEC");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        printf("\n--- Execution Output ---\n");
        printf("%s\n", response.data);
        return 0;
    }
    
    return -1;
}

// ==================== BONUS FEATURES: Hierarchical Folders ====================

int cmd_create_folder(Client *client, const char *folder_path) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_CREATE_FOLDER;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, folder_path, sizeof(msg.header.filename));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send create folder request\n");
        return -1;
    }
    
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "CREATE_FOLDER");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        printf("%s\n", response.data);
        return 0;
    }
    
    return -1;
}

int cmd_move_file(Client *client, const char *src_path, const char *dest_path) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_MOVE_FILE;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, src_path, sizeof(msg.header.filename));
    safe_strncpy(msg.data, dest_path, sizeof(msg.data));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send move request\n");
        return -1;
    }
    
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "MOVE_FILE");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        printf("%s\n", response.data);
        return 0;
    }
    
    return -1;
}

int cmd_view_folder(Client *client, const char *folder_path) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_VIEW_FOLDER;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, folder_path, sizeof(msg.header.filename));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send view folder request\n");
        return -1;
    }
    
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "VIEW_FOLDER");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        printf("%s", response.data);
        return 0;
    }
    
    return -1;
}

// ==================== BONUS FEATURES: Access Requests ====================

int cmd_request_access(Client *client, const char *filename, const char *permission) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_REQUEST_ACCESS;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    safe_strncpy(msg.data, permission, sizeof(msg.data));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send request access\n");
        return -1;
    }
    
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "REQUEST_ACCESS");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        printf("%s\n", response.data);
        return 0;
    }
    
    return -1;
}

int cmd_approve_access(Client *client, const char *filename, const char *requester) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_APPROVE_ACCESS;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    safe_strncpy(msg.data, requester, sizeof(msg.data));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send approve access\n");
        return -1;
    }
    
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "APPROVE_ACCESS");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        printf("%s\n", response.data);
        return 0;
    }
    
    return -1;
}

int cmd_deny_access(Client *client, const char *filename, const char *requester) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_DENY_ACCESS;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    safe_strncpy(msg.data, requester, sizeof(msg.data));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send deny access\n");
        return -1;
    }
    
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "DENY_ACCESS");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        printf("%s\n", response.data);
        return 0;
    }
    
    return -1;
}

int cmd_list_access_requests(Client *client) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_LIST_ACCESS_REQUESTS;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send list requests\n");
        return -1;
    }
    
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "LIST_ACCESS_REQUESTS");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        printf("%s", response.data);
        return 0;
    }
    
    return -1;
}

int cmd_checkpoint(Client *client, const char *filename, const char *tag) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_CHECKPOINT;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    safe_strncpy(msg.data, tag, sizeof(msg.data)); // checkpoint tag in data field
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send checkpoint request\n");
        return -1;
    }
    
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "CHECKPOINT");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        if (response.header.type == MSG_SUCCESS) {
            printf("Checkpoint '%s' created for file '%s'\n", tag, filename);
            return 0;
        } else {
            printf("ERROR: %s\n", response.data);
        }
    }
    
    return -1;
}

int cmd_view_checkpoint(Client *client, const char *filename, const char *tag) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_VIEW_CHECKPOINT;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    safe_strncpy(msg.data, tag, sizeof(msg.data)); // checkpoint tag in data field
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send view checkpoint request\n");
        return -1;
    }
    
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "VIEW_CHECKPOINT");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        if (response.header.type == MSG_SUCCESS || response.header.type == MSG_DATA_PACKET) {
            printf("\n--- Checkpoint Content: %s (tag: %s) ---\n", filename, tag);
            printf("%s\n", response.data);
            printf("--- End of Checkpoint ---\n");
            return 0;
        } else {
            printf("ERROR: %s\n", response.data);
        }
    }
    
    return -1;
}

int cmd_revert(Client *client, const char *filename, const char *tag) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_REVERT_CHECKPOINT;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    safe_strncpy(msg.data, tag, sizeof(msg.data)); // checkpoint tag in data field
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send revert checkpoint request\n");
        return -1;
    }
    
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    check_nm_connection(bytes_read, "REVERT");
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        if (response.header.type == MSG_SUCCESS) {
            printf("File '%s' reverted to checkpoint '%s'\n", filename, tag);
            return 0;
        } else {
            printf("ERROR: %s\n", response.data);
        }
    }
    
    return -1;
}

int cmd_list_checkpoints(Client *client, const char *filename) {
    Message msg;
    memset(&msg, 0, sizeof(msg));
    msg.header.type = MSG_LIST_CHECKPOINTS;
    safe_strncpy(msg.header.username, client->username, sizeof(msg.header.username));
    safe_strncpy(msg.header.filename, filename, sizeof(msg.header.filename));
    
    char buffer[MAX_BUFFER_SIZE];
    serialize_message(&msg, buffer, sizeof(buffer));
    
    if (send(client->nm_socket, buffer, strlen(buffer), 0) < 0) {
        printf("ERROR: Failed to send list checkpoints request\n");
        return -1;
    }
    
    int bytes_read = recv(client->nm_socket, buffer, sizeof(buffer) - 1, 0);
    if (bytes_read <= 0) {
        printf("ERROR: No response from Name Server\n");
        return -1;
    }
    
    buffer[bytes_read] = '\0';
    Message response;
    if (deserialize_message(buffer, &response) == 0) {
        printf("%s\n", response.data);
        return 0;
    }
    
    return -1;
}



// ==================== Utility Functions ====================

void parse_command(const char *input, char *command, char *arg1, char *arg2, char *arg3) {
    command[0] = arg1[0] = arg2[0] = arg3[0] = '\0';
    sscanf(input, "%s %s %s %s", command, arg1, arg2, arg3);
}

void print_help() {
    printf("\n");
    printf(COLOR_BOLD COLOR_CYAN "╔════════════════════════════════════════════════════════════════════╗\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║" COLOR_RESET COLOR_BOLD BG_CYAN COLOR_WHITE "                    📚 Docs++ Client Interface                     " COLOR_RESET COLOR_BOLD COLOR_CYAN "║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "╠════════════════════════════════════════════════════════════════════╣\n" COLOR_RESET);
    
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_YELLOW "📁 File Operations" COLOR_CYAN "                                                ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "CREATE" COLOR_RESET " <filename>          - Create a new file" COLOR_CYAN "                 ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "VIEW" COLOR_RESET " [flags]               - List files (flags: -a, -l, -al)" COLOR_CYAN "  ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "READ" COLOR_RESET " <filename>            - Read file contents" COLOR_CYAN "               ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "WRITE" COLOR_RESET " <filename> <sent_no> - Write to file sentence" COLOR_CYAN "          ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "DELETE" COLOR_RESET " <filename>          - Delete a file (owner only)" COLOR_CYAN "       ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "UNDO" COLOR_RESET " <filename>            - Undo last change" COLOR_CYAN "                ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "INFO" COLOR_RESET " <filename>            - Get file metadata" COLOR_CYAN "               ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "STREAM" COLOR_RESET " <filename>          - Stream file word-by-word" COLOR_CYAN "        ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "╠════════════════════════════════════════════════════════════════════╣\n" COLOR_RESET);
    
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_YELLOW "🔒 Access Control" COLOR_CYAN "                                                 ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "ADDACCESS -R" COLOR_RESET " <file> <user> - Grant read access" COLOR_CYAN "               ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "ADDACCESS -W" COLOR_RESET " <file> <user> - Grant write access" COLOR_CYAN "              ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "REMACCESS" COLOR_RESET " <file> <user>    - Remove access" COLOR_CYAN "                   ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "LIST" COLOR_RESET "                       - List all users" COLOR_CYAN "                  ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "╠════════════════════════════════════════════════════════════════════╣\n" COLOR_RESET);
    
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_YELLOW "📂 Hierarchical Folders (Bonus)" COLOR_CYAN "                                   ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "CREATEFOLDER" COLOR_RESET " <path>        - Create a new folder" COLOR_CYAN "             ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "MOVE" COLOR_RESET " <src> <dest>          - Move file to folder" COLOR_CYAN "            ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "VIEWFOLDER" COLOR_RESET " <path>          - View folder contents" COLOR_CYAN "           ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "╠════════════════════════════════════════════════════════════════════╣\n" COLOR_RESET);
    
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_YELLOW "✋ Access Requests (Bonus)" COLOR_CYAN "                                        ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "REQUESTACCESS -R/-W" COLOR_RESET " <file> - Request file access" COLOR_CYAN "            ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "APPROVEACCESS" COLOR_RESET " <file> <user>- Approve access request" COLOR_CYAN "        ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "DENYACCESS" COLOR_RESET " <file> <user>   - Deny access request" COLOR_CYAN "           ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "LISTREQUESTS" COLOR_RESET "               - List pending requests" COLOR_CYAN "          ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "╠════════════════════════════════════════════════════════════════════╣\n" COLOR_RESET);
    
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_YELLOW "💾 Checkpoints (Bonus)" COLOR_CYAN "                                            ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "CHECKPOINT" COLOR_RESET " <file> <tag>    - Create a checkpoint" COLOR_CYAN "            ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "VIEWCHECKPOINT" COLOR_RESET " <file> <tag>- View checkpoint content" COLOR_CYAN "        ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "REVERT" COLOR_RESET " <file> <tag>        - Revert to checkpoint" COLOR_CYAN "          ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "LISTCHECKPOINTS" COLOR_RESET " <file>     - List all checkpoints for file" COLOR_CYAN "  ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "╠════════════════════════════════════════════════════════════════════╣\n" COLOR_RESET);
    
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_YELLOW "⚙️  Other Commands" COLOR_CYAN "                                                ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "EXEC" COLOR_RESET " <filename>            - Execute file as shell script" COLOR_CYAN "  ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "HELP" COLOR_RESET "                       - Show this help" COLOR_CYAN "                 ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "║ " COLOR_RESET "  " COLOR_GREEN "EXIT" COLOR_RESET "                       - Quit client" COLOR_CYAN "                    ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_CYAN "╚════════════════════════════════════════════════════════════════════╝\n" COLOR_RESET);
    printf("\n");
}

void run_interactive_mode(Client *client) {
    char input[1024];
    char command[MAX_COMMAND];
    char arg1[MAX_FILENAME];
    char arg2[MAX_USERNAME];
    char arg3[64];
    
    // Print welcome banner
    printf("\n");
    printf(COLOR_BOLD COLOR_MAGENTA "╔══════════════════════════════════════════════════════════════════════╗\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_MAGENTA "║                                                                      ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_MAGENTA "║" COLOR_RESET COLOR_BOLD "           🌟  Welcome to Docs++ Distributed File System  🌟          " COLOR_BOLD COLOR_MAGENTA "║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_MAGENTA "║                                                                      ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_MAGENTA "║" COLOR_RESET "  " COLOR_CYAN "Connected as:" COLOR_RESET " " COLOR_BOLD COLOR_GREEN "%s" COLOR_RESET "                                                " COLOR_BOLD COLOR_MAGENTA "║\n" COLOR_RESET, client->username);
    printf(COLOR_BOLD COLOR_MAGENTA "║                                                                      ║\n" COLOR_RESET);
    printf(COLOR_BOLD COLOR_MAGENTA "╚══════════════════════════════════════════════════════════════════════╝\n" COLOR_RESET);
    printf("\n");
    
    print_help();
    
    while (1) 
    {
        printf(COLOR_BOLD COLOR_BLUE "%s" COLOR_YELLOW "@" COLOR_CYAN "docs++" COLOR_MAGENTA "> " COLOR_RESET, client->username);
        if (fgets(input, sizeof(input), stdin) == NULL) {
            break;
        }
        
        // Remove newline
        input[strcspn(input, "\n")] = 0;
        
        if (strlen(input) == 0) 
        {
            continue;
        }
        
        parse_command(input, command, arg1, arg2, arg3);
        
        // Convert command to uppercase
        for (int i = 0; command[i]; i++) 
        {
            command[i] = toupper(command[i]);
        }
        
        if (strcmp(command, "EXIT") == 0 || strcmp(command, "QUIT") == 0) 
        {
            printf("\n");
            printf(COLOR_BOLD COLOR_MAGENTA "╔══════════════════════════════════════════════════════════════════════╗\n" COLOR_RESET);
            printf(COLOR_BOLD COLOR_MAGENTA "║                                                                      ║\n" COLOR_RESET);
            printf(COLOR_BOLD COLOR_MAGENTA "║" COLOR_RESET COLOR_BOLD "                    👋 Thank you for using Docs++!                    " COLOR_BOLD COLOR_MAGENTA "║\n" COLOR_RESET);
            printf(COLOR_BOLD COLOR_MAGENTA "║" COLOR_RESET "                         " COLOR_GREEN "Session ended successfully" COLOR_RESET "                       " COLOR_BOLD COLOR_MAGENTA "║\n" COLOR_RESET);
            printf(COLOR_BOLD COLOR_MAGENTA "║                                                                      ║\n" COLOR_RESET);
            printf(COLOR_BOLD COLOR_MAGENTA "╚══════════════════════════════════════════════════════════════════════╝\n" COLOR_RESET);
            printf("\n");
            break;
        } else if (strcmp(command, "HELP") == 0) {
            print_help();
        } else if (strcmp(command, "CREATE") == 0) {
            if (strlen(arg1) > 0) {
                cmd_create(client, arg1);
            } else {
                printf("Usage: CREATE <filename>\n");
            }
        } else if (strcmp(command, "VIEW") == 0) {
            cmd_view(client, arg1);
        } else if (strcmp(command, "READ") == 0) {
            if (strlen(arg1) > 0) {
                cmd_read(client, arg1);
            } else {
                printf("Usage: READ <filename>\n");
            }
        } else if (strcmp(command, "WRITE") == 0) {
            if (strlen(arg1) > 0 && strlen(arg2) > 0) {
                int sent_no = atoi(arg2);
                cmd_write(client, arg1, sent_no);
            } else {
                printf("Usage: WRITE <filename> <sentence_number>\n");
            }
        } else if (strcmp(command, "DELETE") == 0) {
            if (strlen(arg1) > 0) {
                cmd_delete(client, arg1);
            } else {
                printf("Usage: DELETE <filename>\n");
            }
        } else if (strcmp(command, "UNDO") == 0) {
            if (strlen(arg1) > 0) {
                cmd_undo(client, arg1);
            } else {
                printf("Usage: UNDO <filename>\n");
            }
        } else if (strcmp(command, "INFO") == 0) {
            if (strlen(arg1) > 0) {
                cmd_info(client, arg1);
            } else {
                printf("Usage: INFO <filename>\n");
            }
        } else if (strcmp(command, "STREAM") == 0) {
            if (strlen(arg1) > 0) {
                cmd_stream(client, arg1);
            } else {
                printf("Usage: STREAM <filename>\n");
            }
        } else if (strcmp(command, "LIST") == 0) {
            cmd_list_users(client);
        } else if (strcmp(command, "ADDACCESS") == 0) {
            if (strlen(arg1) > 0 && strlen(arg2) > 0 && strlen(arg3) > 0) {
                const char *perm = (arg1[0] == '-' && arg1[1] == 'W') ? "W" : "R";
                cmd_add_access(client, arg2, arg3, perm);
            } else {
                printf("Usage: ADDACCESS -R/-W <filename> <username>\n");
            }
        } else if (strcmp(command, "REMACCESS") == 0) {
            if (strlen(arg1) > 0 && strlen(arg2) > 0) {
                cmd_remove_access(client, arg1, arg2);
            } else {
                printf("Usage: REMACCESS <filename> <username>\n");
            }
        } else if (strcmp(command, "EXEC") == 0) {
            if (strlen(arg1) > 0) {
                cmd_exec(client, arg1);
            } else {
                printf("Usage: EXEC <filename>\n");
            }
        } else if (strcmp(command, "CREATEFOLDER") == 0) {
            if (strlen(arg1) > 0) {
                cmd_create_folder(client, arg1);
            } else {
                printf("Usage: CREATEFOLDER <folder_path>\n");
            }
        } else if (strcmp(command, "MOVE") == 0) {
            if (strlen(arg1) > 0 && strlen(arg2) > 0) {
                cmd_move_file(client, arg1, arg2);
            } else {
                printf("Usage: MOVE <source> <destination>\n");
            }
        } else if (strcmp(command, "VIEWFOLDER") == 0) {
            if (strlen(arg1) > 0) {
                cmd_view_folder(client, arg1);
            } else {
                printf("Usage: VIEWFOLDER <folder_path>\n");
            }
        } else if (strcmp(command, "REQUESTACCESS") == 0) {
            if (strlen(arg1) > 0 && strlen(arg2) > 0) {
                const char *perm = (arg1[0] == '-' && arg1[1] == 'W') ? "W" : "R";
                cmd_request_access(client, arg2, perm);
            } else {
                printf("Usage: REQUESTACCESS -R/-W <filename>\n");
            }
        } else if (strcmp(command, "APPROVEACCESS") == 0) {
            if (strlen(arg1) > 0 && strlen(arg2) > 0) {
                cmd_approve_access(client, arg1, arg2);
            } else {
                printf("Usage: APPROVEACCESS <filename> <username>\n");
            }
        } else if (strcmp(command, "DENYACCESS") == 0) {
            if (strlen(arg1) > 0 && strlen(arg2) > 0) {
                cmd_deny_access(client, arg1, arg2);
            } else {
                printf("Usage: DENYACCESS <filename> <username>\n");
            }
        } else if (strcmp(command, "LISTREQUESTS") == 0) {
            cmd_list_access_requests(client);
        } else if (strcmp(command, "CHECKPOINT") == 0) {
            if (arg1[0] != '\0' && arg2[0] != '\0') {
                cmd_checkpoint(client, arg1, arg2);
            } else {
                printf("Usage: CHECKPOINT <filename> <tag>\n");
            }
        } else if (strcmp(command, "VIEWCHECKPOINT") == 0) {
            if (arg1[0] != '\0' && arg2[0] != '\0') {
                cmd_view_checkpoint(client, arg1, arg2);
            } else {
                printf("Usage: VIEWCHECKPOINT <filename> <tag>\n");
            }
        } else if (strcmp(command, "REVERT") == 0) {
            if (arg1[0] != '\0' && arg2[0] != '\0') {
                cmd_revert(client, arg1, arg2);
            } else {
                printf("Usage: REVERT <filename> <tag>\n");
            }
        } else if (strcmp(command, "LISTCHECKPOINTS") == 0) {
            if (arg1[0] != '\0') {
                cmd_list_checkpoints(client, arg1);
            } else {
                printf("Usage: LISTCHECKPOINTS <filename>\n");
            }
        } else {
            printf("Unknown command: %s\n", command);
            printf("Type HELP for available commands\n");
        }
    }
}
