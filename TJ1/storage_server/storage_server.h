#ifndef STORAGE_SERVER_H
#define STORAGE_SERVER_H

#include "../common/protocol.h"
#include <pthread.h>
#include <arpa/inet.h>

#define MAX_FILES 1000
#define MAX_WORDS_PER_SENTENCE 100
#define MAX_SENTENCES 1000
#define WORD_SIZE 256
#define MAX_PATH 512

// Word structure
typedef struct {
    char text[WORD_SIZE];
    int trailing_spaces; // number of spaces after this word when serializing
} Word;

// Sentence structure with delimiter
typedef struct {
    Word *words;
    int word_count;
    int word_capacity;
    char delimiter;  // '.', '!', '?', or '\0' for no delimiter
    pthread_mutex_t sentence_mutex;  // Per-sentence write lock for concurrent writes to different sentences
    
    // Shadow buffer for uncommitted writes (staging area)
    Word *shadow_words;  // NULL if no active write session
    int shadow_word_count;
    int shadow_word_capacity;
    char shadow_delimiter;
    int locked_by_client;  // Client socket FD that holds the lock, or -1 if unlocked
} Sentence;

// ============ TEJASVINI'S PART: Backup Structure for Undo ============
typedef struct {
    char filename[MAX_FILENAME];
    Sentence *sentences;
    int sentence_count;
    time_t backup_time;
    // ============ PERSISTENCE: Include metadata in backups ============
    char owner[MAX_USERNAME];
    time_t created_time;
    time_t modified_time;
    time_t accessed_time;
    // ============ END PERSISTENCE ============
} FileBackup;
// ============ END TEJASVINI'S PART ============

// ============ PERSISTENCE: File Metadata Structure ============
typedef struct {
    char filename[MAX_FILENAME];
    char owner[MAX_USERNAME];
    time_t created_time;
    time_t modified_time;
    time_t accessed_time;
    int permissions;  // Future use for access control
} SSFileMetadata;
// ============ END PERSISTENCE ============

// File data structure
typedef struct {
    char filename[MAX_FILENAME];
    char owner[MAX_USERNAME];
    Sentence *sentences;
    int sentence_count;
    int sentence_capacity;
    time_t created_time;
    time_t modified_time;
    time_t accessed_time;  // Track last access time
    pthread_rwlock_t file_rwlock;  // Read-write lock: multiple readers OR one writer
} FileData;

// Forward declaration
typedef struct StorageServer StorageServer;

// Client thread arguments for concurrent handling
typedef struct {
    StorageServer *ss;
    int client_socket;
    char client_ip[INET_ADDRSTRLEN];
    int client_port;
} ClientThreadArgs;

// Storage Server structure
struct StorageServer {
    char ss_id[64];
    char ip[64];
    int nm_port;
    int client_port;
    char storage_path[MAX_PATH];
    
    int nm_socket;
    int client_socket;
    
    FileData files[MAX_FILES];
    int file_count;
    pthread_mutex_t files_mutex;
    
    // ============ TEJASVINI'S PART: Backup for Undo ============
    FileBackup backups[MAX_FILES];
    int backup_count;
    pthread_mutex_t backup_mutex;
    // ============ END TEJASVINI'S PART ============
    
    int running;
};



// Initialization and cleanup
void init_storage_server(StorageServer *ss, const char *ss_id, const char *ip,
                         int nm_port, int client_port, const char *storage_path);
void cleanup_storage_server(StorageServer *ss);

// Name Server communication
int connect_to_nm(StorageServer *ss, const char *nm_ip, int nm_port);
int send_file_list_to_nm(StorageServer *ss);
void* handle_nm_commands(void *arg);

// Client communication
void* handle_client_connections(void *arg);
void handle_client_request(StorageServer *ss, int client_socket);

// File operations
int create_file(StorageServer *ss, const char *filename, const char *owner);
int delete_file(StorageServer *ss, const char *filename);
int read_file_content(StorageServer *ss, const char *filename, char *buffer, int buffer_size);

// File I/O
int load_file_from_disk(StorageServer *ss, const char *filename);
int save_file_to_disk(StorageServer *ss, FileData *file);

// ============ PERSISTENCE: Metadata and Startup Functions ============
int save_file_metadata(StorageServer *ss, FileData *file);
int load_file_metadata(StorageServer *ss, const char *filename, SSFileMetadata *metadata);
int scan_and_load_existing_files(StorageServer *ss);
int ensure_metadata_directory(StorageServer *ss);
char* get_metadata_path(StorageServer *ss, const char *filename, char *path, size_t path_size);
int load_all_files_on_startup(StorageServer *ss);
// ============ END PERSISTENCE ============

// Sentence parsing
int parse_file_to_sentences(FileData *file, const char *content);
int serialize_sentences_to_text(FileData *file, char *buffer, int buffer_size);

// ============ TEJASVINI'S PART: Write and Undo Operations ============

// Write operations
int write_to_sentence(StorageServer *ss, const char *filename, int sentence_index,
                     int word_index, const char *words[], int word_count);
int set_sentence_delimiter(StorageServer *ss, const char *filename, int sentence_index, char delimiter);
int commit_write(StorageServer *ss, const char *filename, int client_socket);

// Undo functionality
int undo_last_change(StorageServer *ss, const char *filename);
int undo_file_changes(StorageServer *ss, const char *filename);
int create_backup(StorageServer *ss, const char *filename);

// File info
int get_file_info(StorageServer *ss, const char *filename, char *response, int response_size);

// ============ FILE EXECUTION: Get File Content ============
int get_file_content(StorageServer *ss, const char *filename, char *response, int response_size);
// ============ END FILE EXECUTION ============

// ============ END TEJASVINI'S PART ============

#endif // STORAGE_SERVER_H
