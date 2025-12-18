#ifndef NAME_SERVER_H
#define NAME_SERVER_H

#include "../common/protocol.h"
#include <pthread.h>

// Maximum limits
#define MAX_STORAGE_SERVERS 50
#define MAX_CLIENTS 100
#define MAX_FILES 1000
#define MAX_USERS 100

// Storage Server Info
typedef struct {
    char ss_id[64];
    char ip[MAX_IP];
    int nm_port;
    int client_port;
    int socket_fd;
    int is_active;
    char files[MAX_FILES][MAX_FILENAME];
    int file_count;
} StorageServerInfo;

// Client Info
typedef struct {
    char username[MAX_USERNAME];
    char ip[MAX_IP];
    int socket_fd;
    int is_active;
} ClientInfo;

// File Location Mapping
typedef struct {
    char filename[MAX_FILENAME];
    char ss_id[64];
    char owner[MAX_USERNAME];
    int ss_index;
} FileLocation;


// Access Control Entry
typedef struct {
    char username[MAX_USERNAME];
    AccessPermission permission;
} AccessEntry;

// File Access Control List
typedef struct {
    char filename[MAX_FILENAME];
    AccessEntry entries[MAX_USERS];
    int entry_count;
} FileACL;

// Sentence Lock Entry
typedef struct {
    char filename[MAX_FILENAME];
    int sentence_index;
    char locked_by[MAX_USERNAME];
    time_t lock_time;
} SentenceLock;

// Pending Access Request
typedef struct {
    char requester[MAX_USERNAME];
    char filename[MAX_FILENAME];
    AccessPermission requested_permission;
    time_t request_time;
    int is_pending;
} PendingAccessRequest;

// Folder Entry
typedef struct {
    char folder_path[MAX_FILENAME];
    char owner[MAX_USERNAME];
} FolderEntry;

// ============ CHECKPOINT MANAGEMENT ============
// Checkpoint Entry
typedef struct {
    char filename[MAX_FILENAME];
    char checkpoint_id[64];
    char tag[128];
    char owner[MAX_USERNAME];
    time_t timestamp;
    char backup_path[MAX_FILENAME];  // Path to backup file on SS
} CheckpointEntry;

// ============ FAULT TOLERANCE & REPLICATION ============
// Replication Configuration
#define MAX_REPLICAS 3

// Storage Server Health Status
typedef enum {
    SS_HEALTHY = 0,
    SS_DEGRADED = 1,
    SS_FAILED = 2,
    SS_RECOVERING = 3
} SSHealthStatus;

// File Replica Information
typedef struct {
    char filename[MAX_FILENAME];
    char primary_ss_id[64];
    char replica_ss_ids[MAX_REPLICAS][64];
    int replica_count;
    time_t last_sync;
} FileReplicaInfo;

// SS Health Monitoring
typedef struct {
    char ss_id[64];
    SSHealthStatus status;
    time_t last_heartbeat;
    int consecutive_failures;
    time_t recovery_started;
} SSHealthInfo;


// ============ EFFICIENT SEARCH: Hash Table and Cache Structures ============
#define HASH_TABLE_SIZE 1024
#define CACHE_SIZE 128
#define CACHE_TTL_SECONDS 300  // 5 minutes cache TTL

// Hash table node for file location mapping
typedef struct FileHashNode {
    char filename[MAX_FILENAME];
    int file_location_index;
    struct FileHashNode *next;
} FileHashNode;

// Cache entry for recent searches
typedef struct {
    char filename[MAX_FILENAME];
    int ss_index;
    char ss_id[64];
    char owner[MAX_USERNAME];
    time_t cached_time;
    int valid;
} SearchCacheEntry;

// Trie node for prefix-based file search
typedef struct TrieNode {
    struct TrieNode *children[256];  // For all ASCII characters
    int *file_indices;  // Array of file location indices
    int file_count;
    int file_capacity;
    int is_end_of_name;
} TrieNode;

// Search statistics for optimization
typedef struct {
    long total_searches;
    long cache_hits;
    long hash_hits;
    long linear_searches;
    double avg_search_time_ms;
} SearchStats;
// ============ END EFFICIENT SEARCH ============

// Name Server State
typedef struct {
    StorageServerInfo storage_servers[MAX_STORAGE_SERVERS];
    int ss_count;
    pthread_mutex_t ss_mutex;
    
    ClientInfo clients[MAX_CLIENTS];
    int client_count;
    pthread_mutex_t client_mutex;
    
    FileLocation file_locations[MAX_FILES];
    int file_count;
    pthread_mutex_t file_mutex;
    

    FileACL access_lists[MAX_FILES];
    int acl_count;
    pthread_mutex_t acl_mutex;
    
    SentenceLock sentence_locks[MAX_FILES * 10]; // Max 10 locks per file
    int lock_count;
    pthread_mutex_t lock_mutex;
    
    PendingAccessRequest access_requests[MAX_USERS * MAX_FILES];
    int request_count;
    pthread_mutex_t request_mutex;
    
    FolderEntry folders[MAX_FILES];
    int folder_count;
    pthread_mutex_t folder_mutex;
    
    // ============ CHECKPOINT MANAGEMENT ============
    CheckpointEntry checkpoints[MAX_FILES * 10];  // Max 10 checkpoints per file
    int checkpoint_count;
    pthread_mutex_t checkpoint_mutex;
    
    // ============ FAULT TOLERANCE & REPLICATION ============
    FileReplicaInfo replicas[MAX_FILES];
    int replica_count;
    pthread_mutex_t replica_mutex;
    
    SSHealthInfo ss_health[MAX_STORAGE_SERVERS];
    pthread_mutex_t health_mutex;
    
    int replication_enabled;
    int heartbeat_interval;  // seconds
    int failure_threshold;   // consecutive missed heartbeats

    
    // ============ EFFICIENT SEARCH: Hash Table, Cache, and Trie ============
    FileHashNode *file_hash_table[HASH_TABLE_SIZE];
    pthread_mutex_t hash_mutex;
    
    SearchCacheEntry search_cache[CACHE_SIZE];
    int cache_head;  // For LRU replacement
    pthread_mutex_t cache_mutex;
    
    TrieNode *file_trie_root;
    pthread_mutex_t trie_mutex;
    
    SearchStats search_stats;
    pthread_mutex_t stats_mutex;
    // ============ END EFFICIENT SEARCH ============
    
    int ss_listen_port;
    int client_listen_port;
    int running;
} NameServer;


void init_name_server(NameServer *ns, int ss_port, int client_port);
void* handle_ss_connections(void *arg);
void* handle_client_connections(void *arg);
void* handle_ss_client(void *arg);
void* handle_client_request(void *arg);
int register_storage_server(NameServer *ns, int socket_fd, const SSRegisterInfo *info);
int register_client(NameServer *ns, int socket_fd, const char *username, const char *ip);


int handle_create_file(NameServer *ns, const char *username, const char *filename, char *response);
int handle_view_files(NameServer *ns, const char *username, const char *flags, char *response);
int handle_read_file(NameServer *ns, const char *username, const char *filename, SSAddressInfo *ss_info);
int handle_delete_file(NameServer *ns, const char *username, const char *filename, char *response);


int handle_undo_file(NameServer *ns, const char *username, const char *filename, char *response);
int handle_info_file(NameServer *ns, const char *username, const char *filename, char *response);
// helper to get SS address with permission check
int handle_get_ss_with_permission(NameServer *ns, const char *username, const char *filename, AccessPermission required, SSAddressInfo *ss_info);


// ============ FILE EXECUTION: EXEC Function ============
int handle_exec_file(NameServer *ns, const char *username, const char *filename, char *response);
// ============ END FILE EXECUTION ============


int check_file_permission(NameServer *ns, const char *filename, const char *username, AccessPermission required);
int handle_add_access(NameServer *ns, const char *owner, const char *filename, const char *target_user, AccessPermission perm, char *response);
int handle_remove_access(NameServer *ns, const char *owner, const char *filename, const char *target_user, char *response);
int handle_list_users(NameServer *ns, char *response);

// ACL Persistence
void save_acl_to_disk(NameServer *ns);
void load_acl_from_disk(NameServer *ns);


int acquire_sentence_lock(NameServer *ns, const char *filename, int sentence_index, const char *username);
int release_sentence_lock(NameServer *ns, const char *filename, int sentence_index, const char *username);
int is_sentence_locked(NameServer *ns, const char *filename, int sentence_index, const char *username);

// Bonus: Hierarchical Folders
int handle_create_folder(NameServer *ns, const char *username, const char *folder_path, char *response);
int handle_move_file(NameServer *ns, const char *username, const char *src_path, const char *dest_path, char *response);
int handle_view_folder(NameServer *ns, const char *username, const char *folder_path, char *response);

// Bonus: Access Requests
int handle_request_access(NameServer *ns, const char *requester, const char *filename, AccessPermission perm, char *response);
int handle_approve_access(NameServer *ns, const char *owner, const char *filename, const char *requester, char *response);
int handle_deny_access(NameServer *ns, const char *owner, const char *filename, const char *requester, char *response);
int handle_list_access_requests(NameServer *ns, const char *owner, char *response);

// ============ CHECKPOINT MANAGEMENT ============
int handle_checkpoint(NameServer *ns, const char *username, const char *filename, const char *tag, char *response);
int handle_view_checkpoint(NameServer *ns, const char *username, const char *filename, const char *tag, char *response);
int handle_revert_checkpoint(NameServer *ns, const char *username, const char *filename, const char *tag, char *response);
int handle_list_checkpoints(NameServer *ns, const char *username, const char *filename, char *response);

// ============ FAULT TOLERANCE & REPLICATION ============
int init_replication_system(NameServer *ns);
int replicate_file(NameServer *ns, const char *filename, const char *primary_ss_id);
int handle_ss_failure(NameServer *ns, const char *ss_id);
int handle_ss_recovery(NameServer *ns, const char *ss_id);
void* heartbeat_monitor_thread(void *arg);
void* replication_sync_thread(void *arg);
int get_replica_ss_for_file(NameServer *ns, const char *filename, char *replica_ss_id);
int sync_file_replicas(NameServer *ns, const char *filename);

// ============ UNIQUE FACTOR: Advanced Features ============
int handle_smart_backup(NameServer *ns, const char *username, const char *filename, char *response);
int handle_file_analytics(NameServer *ns, const char *username, const char *filename, char *response);
int handle_auto_recovery(NameServer *ns, const char *filename, char *response);
int handle_system_status(NameServer *ns, const char *username, char *response);
void* intelligent_load_balancer_thread(void *arg);


// ============ EFFICIENT SEARCH: Hash Table and Search Functions ============
// Hash function for filename
unsigned int hash_filename(const char *filename);

// Hash table operations
int hash_table_insert(NameServer *ns, const char *filename, int file_location_index);
int hash_table_find(NameServer *ns, const char *filename);
void hash_table_remove(NameServer *ns, const char *filename);
void hash_table_init(NameServer *ns);
void hash_table_cleanup(NameServer *ns);

// Cache operations
int cache_find(NameServer *ns, const char *filename, int *ss_index);
void cache_insert(NameServer *ns, const char *filename, int ss_index, const char *ss_id, const char *owner);
void cache_invalidate(NameServer *ns, const char *filename);
void cache_cleanup_expired(NameServer *ns);

// Trie operations for prefix search
TrieNode* trie_create_node();
void trie_insert(NameServer *ns, const char *filename, int file_location_index);
void trie_remove(NameServer *ns, const char *filename, int file_location_index);
int trie_prefix_search(NameServer *ns, const char *prefix, char results[][MAX_FILENAME], int max_results);
void trie_cleanup(TrieNode *node);

// Enhanced search functions
int find_ss_for_file_optimized(NameServer *ns, const char *filename);
int search_files_by_pattern(NameServer *ns, const char *pattern, const char *username, char results[][MAX_FILENAME], int max_results);
int search_files_by_owner(NameServer *ns, const char *owner, const char *username, char results[][MAX_FILENAME], int max_results);

// Search statistics and monitoring
void update_search_stats(NameServer *ns, double search_time_ms, int cache_hit, int hash_hit);
void get_search_stats(NameServer *ns, char *stats_buffer, int buffer_size);
void reset_search_stats(NameServer *ns);

// Cache maintenance and advanced search
void* cache_maintenance_thread(void *arg);
int handle_search_files(NameServer *ns, const char *username, const char *search_type, const char *search_term, char *response);
int handle_search_stats(NameServer *ns, const char *username, char *response);

// Performance testing
void benchmark_search_performance(NameServer *ns);
// ============ END EFFICIENT SEARCH ============

// Utility functions
int find_ss_by_id(NameServer *ns, const char *ss_id);
int find_ss_for_file(NameServer *ns, const char *filename);
int select_ss_for_new_file(NameServer *ns); // Load balancing
void cleanup_name_server(NameServer *ns);

#endif // NAME_SERVER_H
