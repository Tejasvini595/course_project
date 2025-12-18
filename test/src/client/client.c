#include "../../include/client.h"

void init_client(ClientState* state) {
    printf("Enter your username: ");
    fgets(state->username, MAX_USERNAME_LEN, stdin);
    state->username[strcspn(state->username, "\n")] = 0;  // Remove newline
    
    strncpy(state->ip, "127.0.0.1", INET_ADDRSTRLEN);
    state->nm_socket = -1;
    state->ss_socket = -1;
    
    printf("Welcome, %s!\n", state->username);
}

int connect_to_name_server(ClientState* state, const char* nm_ip, int nm_port) {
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
    msg.operation = OP_REGISTER_CLIENT;
    strncpy(msg.username, state->username, MAX_USERNAME_LEN - 1);
    send_message(sock, &msg);
    
    printf("Connected to Name Server at %s:%d\n", nm_ip, nm_port);
    return 0;
}

int connect_to_storage_server(ClientState* state, const char* ss_ip, int ss_port) {
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return -1;
    }
    
    struct sockaddr_in ss_addr;
    memset(&ss_addr, 0, sizeof(ss_addr));
    ss_addr.sin_family = AF_INET;
    ss_addr.sin_port = htons(ss_port);
    inet_pton(AF_INET, ss_ip, &ss_addr.sin_addr);
    
    if (connect(sock, (struct sockaddr*)&ss_addr, sizeof(ss_addr)) < 0) {
        perror("connect");
        close(sock);
        return -1;
    }
    
    state->ss_socket = sock;
    return 0;
}

void handle_view_command(ClientState* state, const char* args) {
    Message msg;
    memset(&msg, 0, sizeof(Message));
    msg.operation = OP_VIEW;
    strncpy(msg.username, state->username, MAX_USERNAME_LEN - 1);
    
    // Parse flags
    msg.flags = 0;
    if (strstr(args, "-a") || strstr(args, "-al") || strstr(args, "-la")) {
        msg.flags |= 0x01;
    }
    if (strstr(args, "-l") || strstr(args, "-al") || strstr(args, "-la")) {
        msg.flags |= 0x02;
    }
    
    send_message(state->nm_socket, &msg);
    
    Message response;
    if (receive_message(state->nm_socket, &response) == 0) {
        if (response.error_code == SUCCESS) {
            printf("%s", response.data);
        } else {
            printf("Error: %s\n", error_to_string(response.error_code));
        }
    }
}

void handle_read_command(ClientState* state, const char* filename) {
    Message msg;
    memset(&msg, 0, sizeof(Message));
    msg.operation = OP_READ;
    strncpy(msg.username, state->username, MAX_USERNAME_LEN - 1);
    strncpy(msg.filename, filename, MAX_FILENAME_LEN - 1);
    
    send_message(state->nm_socket, &msg);
    
    Message response;
    if (receive_message(state->nm_socket, &response) == 0) {
        if (response.error_code == SUCCESS) {
            printf("%s\n", response.data);
        } else {
            printf("Error: %s\n", error_to_string(response.error_code));
        }
    }
}

void handle_create_command(ClientState* state, const char* filename) {
    Message msg;
    memset(&msg, 0, sizeof(Message));
    msg.operation = OP_CREATE;
    strncpy(msg.username, state->username, MAX_USERNAME_LEN - 1);
    strncpy(msg.filename, filename, MAX_FILENAME_LEN - 1);
    
    send_message(state->nm_socket, &msg);
    
    Message response;
    if (receive_message(state->nm_socket, &response) == 0) {
        if (response.error_code == SUCCESS) {
            printf("File Created Successfully!\n");
        } else {
            printf("Error: %s\n", error_to_string(response.error_code));
        }
    }
}

void handle_info_command(ClientState* state, const char* filename) {
    Message msg;
    memset(&msg, 0, sizeof(Message));
    msg.operation = OP_INFO;
    strncpy(msg.username, state->username, MAX_USERNAME_LEN - 1);
    strncpy(msg.filename, filename, MAX_FILENAME_LEN - 1);
    
    send_message(state->nm_socket, &msg);
    
    Message response;
    if (receive_message(state->nm_socket, &response) == 0) {
        if (response.error_code == SUCCESS) {
            printf("%s\n", response.data);
        } else {
            printf("Error: %s\n", error_to_string(response.error_code));
        }
    }
}

void handle_list_command(ClientState* state) {
    Message msg;
    memset(&msg, 0, sizeof(Message));
    msg.operation = OP_LIST;
    strncpy(msg.username, state->username, MAX_USERNAME_LEN - 1);
    
    send_message(state->nm_socket, &msg);
    
    Message response;
    if (receive_message(state->nm_socket, &response) == 0) {
        if (response.error_code == SUCCESS) {
            printf("%s", response.data);
        } else {
            printf("Error: %s\n", error_to_string(response.error_code));
        }
    }
}

void display_help() {
    printf("\nAvailable Commands:\n");
    printf("  VIEW [-a] [-l]              - List files\n");
    printf("  READ <filename>             - Read a file\n");
    printf("  CREATE <filename>           - Create a new file\n");
    printf("  WRITE <filename> <sent_idx> - Write to a file\n");
    printf("  DELETE <filename>           - Delete a file\n");
    printf("  INFO <filename>             - Get file information\n");
    printf("  STREAM <filename>           - Stream file content\n");
    printf("  LIST                        - List all users\n");
    printf("  ADDACCESS -R/-W <file> <usr> - Add access\n");
    printf("  REMACCESS <file> <user>     - Remove access\n");
    printf("  EXEC <filename>             - Execute file commands\n");
    printf("  UNDO <filename>             - Undo last change\n");
    printf("  HELP                        - Show this help\n");
    printf("  EXIT                        - Exit the client\n\n");
}

void parse_command(ClientState* state, const char* command) {
    char cmd[MAX_COMMAND_LEN];
    strncpy(cmd, command, MAX_COMMAND_LEN - 1);
    cmd[MAX_COMMAND_LEN - 1] = '\0';
    
    // Trim newline
    cmd[strcspn(cmd, "\n")] = 0;
    
    // Parse command
    char* token = strtok(cmd, " ");
    if (!token) return;
    
    if (strcasecmp(token, "VIEW") == 0) {
        char* args = strtok(NULL, "");
        handle_view_command(state, args ? args : "");
    }
    else if (strcasecmp(token, "READ") == 0) {
        char* filename = strtok(NULL, " ");
        if (filename) {
            handle_read_command(state, filename);
        } else {
            printf("Usage: READ <filename>\n");
        }
    }
    else if (strcasecmp(token, "CREATE") == 0) {
        char* filename = strtok(NULL, " ");
        if (filename) {
            handle_create_command(state, filename);
        } else {
            printf("Usage: CREATE <filename>\n");
        }
    }
    else if (strcasecmp(token, "INFO") == 0) {
        char* filename = strtok(NULL, " ");
        if (filename) {
            handle_info_command(state, filename);
        } else {
            printf("Usage: INFO <filename>\n");
        }
    }
    else if (strcasecmp(token, "LIST") == 0) {
        handle_list_command(state);
    }
    else if (strcasecmp(token, "HELP") == 0) {
        display_help();
    }
    else {
        printf("Unknown command. Type HELP for available commands.\n");
    }
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <name_server_ip> <name_server_port>\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    
    const char* nm_ip = argv[1];
    int nm_port = atoi(argv[2]);
    
    ClientState state;
    init_client(&state);
    
    if (connect_to_name_server(&state, nm_ip, nm_port) < 0) {
        fprintf(stderr, "Failed to connect to Name Server\n");
        exit(EXIT_FAILURE);
    }
    
    display_help();
    
    char command[MAX_COMMAND_LEN];
    while (1) {
        printf("%s> ", state.username);
        fflush(stdout);
        
        if (!fgets(command, sizeof(command), stdin)) {
            break;
        }
        
        // Check for exit
        if (strncasecmp(command, "EXIT", 4) == 0) {
            printf("Goodbye!\n");
            break;
        }
        
        parse_command(&state, command);
    }
    
    // Send disconnect message
    Message msg;
    memset(&msg, 0, sizeof(Message));
    msg.operation = OP_DISCONNECT;
    send_message(state.nm_socket, &msg);
    
    close(state.nm_socket);
    return 0;
}
