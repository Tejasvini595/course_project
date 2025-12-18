#include "protocol.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

// Simple serialization (for now using a delimiter-based approach)
// Format: TYPE|LENGTH|USERNAME|FILENAME|DATA
int serialize_message(const Message *msg, char *buffer, int buffer_size) {
    int written = snprintf(buffer, buffer_size, "%d|%u|%s|%s|%s",
                          msg->header.type,
                          msg->header.length,
                          msg->header.username,
                          msg->header.filename,
                          msg->data);
    return (written < buffer_size) ? written : -1;
}

int deserialize_message(const char *buffer, Message *msg) {
    // Manual parsing to handle empty fields
    memset(msg, 0, sizeof(Message));
    
    const char *ptr = buffer;
    char *endptr;
    
    // Parse type
    int type = (int)strtol(ptr, &endptr, 10);
    if (endptr == ptr || *endptr != '|') return -1;
    msg->header.type = (MessageType)type;
    ptr = endptr + 1;
    
    // Parse length
    msg->header.length = (unsigned int)strtoul(ptr, &endptr, 10);
    if (endptr == ptr || *endptr != '|') return -1;
    ptr = endptr + 1;
    
    // Parse username (can be empty)
    const char *next_pipe = strchr(ptr, '|');
    if (!next_pipe) return -1;
    size_t username_len = next_pipe - ptr;
    if (username_len > 0 && username_len < sizeof(msg->header.username)) {
        strncpy(msg->header.username, ptr, username_len);
        msg->header.username[username_len] = '\0';
    }
    ptr = next_pipe + 1;
    
    // Parse filename (can be empty)
    next_pipe = strchr(ptr, '|');
    if (!next_pipe) return -1;
    size_t filename_len = next_pipe - ptr;
    if (filename_len > 0 && filename_len < sizeof(msg->header.filename)) {
        strncpy(msg->header.filename, ptr, filename_len);
        msg->header.filename[filename_len] = '\0';
    }
    ptr = next_pipe + 1;
    
    // Parse data (rest of the string)
    strncpy(msg->data, ptr, sizeof(msg->data) - 1);
    msg->data[sizeof(msg->data) - 1] = '\0';
    
    return 0;
}

const char* error_code_to_string(ErrorCode code) {
    switch(code) {
        case ERR_SUCCESS: return "Success";
        case ERR_FILE_NOT_FOUND: return "File not found";
        case ERR_FILE_EXISTS: return "File already exists";
        case ERR_PERMISSION_DENIED: return "Permission denied";
        case ERR_INVALID_USER: return "Invalid user";
        case ERR_INVALID_SENTENCE: return "Invalid sentence index";
        case ERR_INVALID_WORD_INDEX: return "Invalid word index";
        case ERR_SENTENCE_LOCKED: return "Sentence is locked by another user";
        case ERR_SERVER_ERROR: return "Internal server error";
        case ERR_CONNECTION_FAILED: return "Connection failed";
        case ERR_INVALID_COMMAND: return "Invalid command";
        case ERR_SS_UNAVAILABLE: return "Storage server unavailable";
        case ERR_PARSE_ERROR: return "Parse error";
        default: return "Unknown error";
    }
}

const char* message_type_to_string(MessageType type) {
    switch(type) {
        case MSG_CLIENT_REGISTER: return "CLIENT_REGISTER";
        case MSG_CREATE_FILE: return "CREATE_FILE";
        case MSG_VIEW_FILES: return "VIEW_FILES";
        case MSG_READ_FILE: return "READ_FILE";
        case MSG_WRITE_FILE: return "WRITE_FILE";
        case MSG_DELETE_FILE: return "DELETE_FILE";
        case MSG_INFO_FILE: return "INFO_FILE";
        case MSG_LIST_USERS: return "LIST_USERS";
        case MSG_ADDACCESS: return "ADDACCESS";
        case MSG_REMACCESS: return "REMACCESS";
        case MSG_UNDO_FILE: return "UNDO_FILE";
        case MSG_STREAM_FILE: return "STREAM_FILE";
        case MSG_EXEC_FILE: return "EXEC_FILE";
        case MSG_SS_CREATE: return "SS_CREATE";
        case MSG_SS_DELETE: return "SS_DELETE";
        case MSG_SS_GET_CONTENT: return "SS_GET_CONTENT";
        case MSG_SS_GET_INFO: return "SS_GET_INFO";
        case MSG_SS_REGISTER: return "SS_REGISTER";
        case MSG_SS_ACK: return "SS_ACK";
        case MSG_SS_FILE_LIST: return "SS_FILE_LIST";
        case MSG_RESPONSE: return "RESPONSE";
        case MSG_SS_ADDRESS: return "SS_ADDRESS";
        case MSG_FILE_LIST: return "FILE_LIST";
        case MSG_USER_LIST: return "USER_LIST";
        case MSG_FILE_INFO: return "FILE_INFO";
        case MSG_CLIENT_READ: return "CLIENT_READ";
        case MSG_CLIENT_WRITE: return "CLIENT_WRITE";
        case MSG_CLIENT_STREAM: return "CLIENT_STREAM";
        case MSG_DATA_PACKET: return "DATA_PACKET";
        case MSG_STOP_PACKET: return "STOP_PACKET";
        case MSG_ERROR: return "ERROR";
        case MSG_SUCCESS: return "SUCCESS";
        default: return "UNKNOWN";
    }
}
