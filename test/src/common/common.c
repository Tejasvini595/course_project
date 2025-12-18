#include "../../include/common.h"

void log_message(const char* component, const char* level, const char* message) {
    time_t now = time(NULL);
    char* timestamp = ctime(&now);
    timestamp[strlen(timestamp) - 1] = '\0'; // Remove newline
    
    printf("[%s] [%s] [%s] %s\n", timestamp, component, level, message);
    fflush(stdout);
    
    // Also log to file
    char log_filename[256];
    snprintf(log_filename, sizeof(log_filename), "logs/%s.log", component);
    FILE* log_file = fopen(log_filename, "a");
    if (log_file) {
        fprintf(log_file, "[%s] [%s] %s\n", timestamp, level, message);
        fclose(log_file);
    }
}

void log_operation(const char* component, const char* username, const char* operation, 
                   const char* filename, const char* ip, int port, ErrorCode status) {
    char log_buffer[MAX_BUFFER_SIZE];
    snprintf(log_buffer, sizeof(log_buffer), 
             "User: %s | Operation: %s | File: %s | IP: %s | Port: %d | Status: %s",
             username, operation, filename, ip, port, error_to_string(status));
    log_message(component, "INFO", log_buffer);
}

char* get_timestamp() {
    static char timestamp[64];
    time_t now = time(NULL);
    struct tm* tm_info = localtime(&now);
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", tm_info);
    return timestamp;
}

int send_message(int socket_fd, Message* msg) {
    ssize_t sent = send(socket_fd, msg, sizeof(Message), 0);
    if (sent < 0) {
        perror("send");
        return -1;
    }
    return 0;
}

int receive_message(int socket_fd, Message* msg) {
    ssize_t received = recv(socket_fd, msg, sizeof(Message), 0);
    if (received <= 0) {
        if (received < 0) {
            perror("recv");
        }
        return -1;
    }
    return 0;
}

const char* error_to_string(ErrorCode error) {
    switch (error) {
        case SUCCESS: return "SUCCESS";
        case ERR_FILE_NOT_FOUND: return "FILE_NOT_FOUND";
        case ERR_PERMISSION_DENIED: return "PERMISSION_DENIED";
        case ERR_FILE_ALREADY_EXISTS: return "FILE_ALREADY_EXISTS";
        case ERR_INVALID_OPERATION: return "INVALID_OPERATION";
        case ERR_SERVER_ERROR: return "SERVER_ERROR";
        case ERR_NETWORK_ERROR: return "NETWORK_ERROR";
        case ERR_SENTENCE_LOCKED: return "SENTENCE_LOCKED";
        case ERR_SENTENCE_OUT_OF_RANGE: return "SENTENCE_OUT_OF_RANGE";
        case ERR_WORD_OUT_OF_RANGE: return "WORD_OUT_OF_RANGE";
        case ERR_STORAGE_SERVER_DOWN: return "STORAGE_SERVER_DOWN";
        case ERR_INVALID_USERNAME: return "INVALID_USERNAME";
        case ERR_NOT_OWNER: return "NOT_OWNER";
        case ERR_INVALID_ARGUMENT: return "INVALID_ARGUMENT";
        default: return "UNKNOWN_ERROR";
    }
}
