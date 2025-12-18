#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>

// Maximum buffer sizes
#define MAX_BUFFER_SIZE 8192
#define MAX_FILENAME 256
#define MAX_USERNAME 64
#define MAX_PATH 512
#define MAX_COMMAND 32
#define MAX_IP 16
#define MAX_CONTENT 4096

// Message Types
typedef enum {
    // Client -> NM
    MSG_CLIENT_REGISTER,
    MSG_CREATE_FILE,
    MSG_VIEW_FILES,
    MSG_READ_FILE,
    MSG_WRITE_FILE,
    MSG_DELETE_FILE,
    MSG_INFO_FILE,
    MSG_LIST_USERS,
    MSG_ADDACCESS,
    MSG_REMACCESS,
    MSG_UNDO_FILE,
    MSG_STREAM_FILE,
    MSG_EXEC_FILE,
    
    // Bonus Features: Hierarchical Folders
    MSG_CREATE_FOLDER,
    MSG_MOVE_FILE,
    MSG_VIEW_FOLDER,
    MSG_RENAME_FILE,  // NM -> SS: Rename file on storage server
    
    // Bonus Features: Checkpoints
    MSG_CHECKPOINT,
    MSG_VIEW_CHECKPOINT,
    MSG_REVERT_CHECKPOINT,
    MSG_LIST_CHECKPOINTS,
    
    // Bonus Features: Request Access
    MSG_REQUEST_ACCESS,
    MSG_APPROVE_ACCESS,
    MSG_DENY_ACCESS,
    MSG_LIST_ACCESS_REQUESTS,
    
    // Efficient Search Features
    MSG_SEARCH_FILES,
    MSG_SEARCH_STATS,
    
    // ============ UNIQUE FACTOR: Advanced Features ============
    MSG_SMART_BACKUP,
    MSG_FILE_ANALYTICS, 
    MSG_AUTO_RECOVERY,
    MSG_SYSTEM_STATUS,
    // ============ END UNIQUE FACTOR ============
    
    // NM -> SS
    MSG_SS_CREATE,
    MSG_SS_DELETE,
    MSG_SS_UNDO,
    MSG_SS_GET_CONTENT,
    MSG_SS_GET_INFO,
    
    // SS -> NM
    MSG_SS_REGISTER,
    MSG_SS_ACK,
    MSG_SS_FILE_LIST,
    
    // NM -> Client
    MSG_RESPONSE,
    MSG_SS_ADDRESS,
    MSG_FILE_LIST,
    MSG_USER_LIST,
    MSG_FILE_INFO,
    
    // Client <-> SS (Direct)
    MSG_CLIENT_READ,
    MSG_CLIENT_WRITE,
    MSG_CLIENT_STREAM,
    MSG_DATA_PACKET,
    MSG_STOP_PACKET,
    
    // Generic
    MSG_ERROR,
    MSG_SUCCESS
} MessageType;

// Error Codes
typedef enum {
    ERR_SUCCESS = 0,
    ERR_FILE_NOT_FOUND,
    ERR_FILE_EXISTS,
    ERR_PERMISSION_DENIED,
    ERR_INVALID_USER,
    ERR_INVALID_SENTENCE,
    ERR_INVALID_WORD_INDEX,
    ERR_SENTENCE_LOCKED,
    ERR_SERVER_ERROR,
    ERR_CONNECTION_FAILED,
    ERR_INVALID_COMMAND,
    ERR_SS_UNAVAILABLE,
    ERR_PARSE_ERROR
} ErrorCode;

// Access Permissions
typedef enum {
    ACCESS_NONE = 0,
    ACCESS_READ = 1,
    ACCESS_WRITE = 2,
    ACCESS_READWRITE = 3
} AccessPermission;

// Message Header
typedef struct {
    MessageType type;
    uint32_t length;
    char username[MAX_USERNAME];
    char filename[MAX_FILENAME];
} MessageHeader;

// SS Registration Info
typedef struct {
    char ss_id[64];
    char ip[MAX_IP];
    int nm_port;
    int client_port;
    int num_files;
} SSRegisterInfo;

// SS Address Info (NM sends to client)
typedef struct {
    char ip[MAX_IP];
    int port;
    char ss_id[64];
} SSAddressInfo;

// File Metadata
typedef struct {
    char filename[MAX_FILENAME];
    char owner[MAX_USERNAME];
    int word_count;
    int char_count;
    long created_time;
    long modified_time;
    long accessed_time;
    int size_bytes;
    AccessPermission access_level; // For current user
} FileMetadata;

// Checkpoint Info
typedef struct {
    char checkpoint_id[64];
    char filename[MAX_FILENAME];
    char tag[128];
    long timestamp;
} CheckpointInfo;

// Access Request
typedef struct {
    char requester[MAX_USERNAME];
    char filename[MAX_FILENAME];
    AccessPermission requested_permission;
    long request_time;
} AccessRequest;

// Request/Response structures
typedef struct {
    MessageHeader header;
    char data[MAX_BUFFER_SIZE];
} Message;

// Function declarations
int serialize_message(const Message *msg, char *buffer, int buffer_size);
int deserialize_message(const char *buffer, Message *msg);
const char* error_code_to_string(ErrorCode code);
const char* message_type_to_string(MessageType type);

#endif // PROTOCOL_H
