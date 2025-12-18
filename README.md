# Docs++ - Distributed Collaborative File System

[![Review Assignment Due Date](https://classroom.github.com/assets/deadline-readme-button-22041afd0340ce965d47ae6ef1cefeee28c7c493a6346c4f15d667ab976d596c.svg)](https://classroom.github.com/a/0ek2UV58)

## 📋 Table of Contents
- [Overview](#overview)
- [System Architecture](#system-architecture)
- [Features Implemented](#features-implemented)
- [Project Structure](#project-structure)
- [Assumptions](#assumptions)
- [Building and Running](#building-and-running)
- [Commands Reference](#commands-reference)
- [Testing](#testing)
- [Technical Details](#technical-details)
- [Team Contributions](#team-contributions)

---
only one undo happens at a time, immediate read update when immediate write, files are seen in all storage servers just like a backup, but write read, delete and all functionalities happen only from one 

## 🎯 Overview

**Docs++ (Docs Plus Plus)** is a distributed, collaborative file system that allows multiple clients to concurrently create, read, write, and manage files stored across multiple storage servers. The system features a centralized Name Server for coordination, efficient search mechanisms, fault tolerance, and advanced collaboration features.

### Key Highlights
- ✅ **Distributed Architecture**: Files distributed across multiple storage servers
- ✅ **Concurrent Access**: Multiple clients can work simultaneously with fine-grained locking
- ✅ **Efficient Search**: O(1)/O(log n) file lookups using hash tables and tries
- ✅ **Fault Tolerance**: Automatic replication, failure detection, and recovery
- ✅ **Advanced Features**: Checkpoints, hierarchical folders, access requests
- ✅ **Comprehensive Testing**: 39+ automated tests covering all features

---

## 🏗️ System Architecture

### Components

```
┌─────────────────────────────────────────────────────────────┐
│                     Name Server (NM)                        │
│  - Client connection handler (Port: 9090)                   │
│  - Storage server manager (Port: 8080)                      │
│  - File location mapping & routing                          │
│  - Access control & permissions                             │
│  - Replication & fault tolerance                            │
│  - Efficient search (hash/trie/cache)                       │
└─────────────────────────────────────────────────────────────┘
                    │                    │
        ┌───────────┴──────────┐        │
        │                      │        │
┌───────▼────────┐    ┌────────▼──────┐│
│  Client 1      │    │  Client 2     ││
│  (user1)       │    │  (user2)      ││
└───────┬────────┘    └────────┬──────┘│
        │                      │        │
        └──────────┬───────────┘        │
                   │                    │
          ┌────────▼────────────────────▼─────────┐
          │                                        │
    ┌─────▼─────┐  ┌──────────┐  ┌──────────┐    │
    │ Storage   │  │ Storage  │  │ Storage  │    │
    │ Server 1  │  │ Server 2 │  │ Server 3 │    │
    │ (8081)    │  │ (8082)   │  │ (8083)   │    │
    └───────────┘  └──────────┘  └──────────┘    │
```

### Communication Flow

1. **Client → NM**: Sends file operation requests
2. **NM → SS**: Routes requests to appropriate storage server(s)
3. **Client ↔ SS**: Direct connection for data transfer (READ, WRITE, STREAM)
4. **SS → NM**: Heartbeat, registration, file lists

---

## ✨ Features Implemented

### 🔹 Core Features (Base Requirements)

#### 1. File Operations
- **CREATE**: Create new files
- **VIEW**: List all files (flags: `-a` all files, `-l` detailed info, `-al` both)
- **READ**: Read complete file contents
- **WRITE**: Write to specific sentences with word-level granularity
  - Format: `<word_index> <content>`
  - Commit with `ETIRW` command
- **DELETE**: Delete files (owner-only)
- **INFO**: Get file metadata (owner, created time, modified time, size)

#### 2. Access Control
- **Owner-based permissions**: Files have designated owners
- **ADDACCESS**: Grant read/write access to users (`-R` or `-W` flags)
- **REMACCESS**: Revoke user access
- **LIST**: List all registered users

#### 3. Concurrent Access
- **File-level read-write locks**: Multiple readers OR single writer
- **Sentence-level write locks**: Multiple clients can write to different sentences simultaneously
- **Shadow buffer mechanism**: Changes staged before commit

#### 4. Advanced Operations
- **UNDO**: Revert last modification to a file
- **STREAM**: Stream file word-by-word with delays
- **EXEC**: Execute file as a shell script

#### 5. Logging & Error Handling
- **Comprehensive logging**: All operations logged to `nm_logs.txt` and `ss_logs.txt`
- **Error codes**: Detailed error messages for all failure scenarios
- **Connection monitoring**: Detects client/server disconnections

---

### 🔹 Bonus Features

#### 1. Hierarchical Folder Structure (10 marks)
- **CREATEFOLDER**: Create nested folder hierarchies
- **MOVE**: Move files between folders
- **VIEWFOLDER**: List folder contents
- **Automatic rename handling**: NM coordinates file renames on SS

#### 2. Checkpoints (15 marks)
- **CHECKPOINT <file> <tag>**: Save file state with a tag
- **VIEWCHECKPOINT <file> <tag>**: View checkpoint content without reverting
- **REVERT <file> <tag>**: Restore file to checkpoint state
- **LISTCHECKPOINTS <file>**: List all checkpoints for a file

#### 3. Request Access (5 marks)
- **REQUESTACCESS -R/-W <file>**: Request read/write access
- **APPROVEACCESS <file> <user>**: Approve pending request (owner-only)
- **DENYACCESS <file> <user>**: Deny pending request (owner-only)
- **LISTREQUESTS**: View all pending access requests

#### 4. Efficient Search (15 marks)
- **Hash Table**: O(1) average-case file lookup
- **Trie (Prefix Tree)**: O(m) prefix-based search where m = pattern length
- **LRU Cache**: Speeds up repeated searches (50-entry cache)
- **Search Statistics**: Track cache hit rate, lookup times
- Commands: `SEARCH <filename>`, `SEARCHSTATS`

#### 5. Fault Tolerance & Replication (15 marks)
- **Asynchronous Replication**: Files automatically replicated to 2-3 storage servers
- **Heartbeat Monitoring**: 10-second heartbeat checks SS health
- **Failure Detection**: 3 consecutive failures trigger SS marked as failed
- **Auto-Recovery**: SS can rejoin and re-sync after restart
- **Intelligent Load Balancing**: Distributes files based on SS load

---

### 🔹 Unique/Advanced Features

#### 1. Persistence Across Restarts
- **Disk-based storage**: All files persisted to disk in SS storage directories
- **Metadata persistence**: Owner, timestamps, permissions saved
- **Auto-recovery**: SS re-registers files on restart

#### 2. Intelligent Caching
- **LRU Cache**: Least Recently Used eviction policy
- **Cache statistics**: Hit rate, miss rate tracking
- **Cache maintenance thread**: Periodic cleanup

#### 3. Enhanced Logging
- **Timestamped logs**: Every operation logged with timestamps
- **Log levels**: INFO, ERROR, DEBUG, WARNING
- **Separate log files**: `nm_logs.txt` for NM, `ss_logs.txt` for each SS

#### 4. Beautiful TUI (Terminal User Interface)
- **Colorful interface**: ANSI color codes for better UX
- **ASCII art banners**: Professional-looking interface
- **Contextual prompts**: Clear command-line prompts

---

## 📂 Project Structure

```
TJ/
├── name_server/
│   ├── name_server.h          # NM header (352 lines)
│   ├── name_server.c          # NM implementation (3641 lines)
│   ├── nm_main.c              # NM entry point (77 lines)
│   └── nm_logs.txt            # NM runtime logs
│
├── storage_server/
│   ├── storage_server.h       # SS header (171 lines)
│   ├── storage_server.c       # SS implementation (2200+ lines)
│   ├── ss_main.c              # SS entry point (149 lines)
│   └── storage_ss*/           # Storage directories for each SS
│       ├── *.txt              # Actual file data
│       └── ss_logs.txt        # SS runtime logs
│
├── client/
│   ├── client.h               # Client header (66 lines)
│   ├── client.c               # Client implementation (1323 lines)
│   └── client_main.c          # Client entry point (92 lines)
│
├── common/
│   ├── protocol.h             # Message protocol definitions (183 lines)
│   ├── protocol.c             # Serialization/deserialization (450+ lines)
│   ├── utils.h                # Utility functions
│   └── utils.c                # Logging, string utilities
│
├── test_framework/
│   ├── test_runner.py         # Main test orchestrator (800+ lines)
│   ├── advanced_tests.py      # Advanced feature tests
│   ├── bonus_tests.py         # Bonus feature tests (700+ lines)
│   ├── quick_test.sh          # Quick test script
│   └── README.md              # Testing documentation
│
├── Makefile                   # Build configuration
├── client_app                 # Client executable
├── nm                         # Name Server executable
└── ss                         # Storage Server executable
```

---

## 📝 Assumptions

### General Assumptions
1. **Network**: All components run on the same network (LAN or localhost)
2. **File Format**: Files stored as sentences with word-level granularity
3. **Text-Only Files**: System restricted to ASCII text files only (no binary data)
4. **TCP Protocol**: All communication uses TCP sockets for reliability
5. **POSIX Environment**: System designed for Linux/Unix environments with POSIX compliance

### File System Assumptions
1. **Ownership**: First creator becomes owner; only owner can DELETE
2. **Permissions**: Owner has full access; others need explicit grants. Those with write access automatically get read, stream, and info access as well
3. **Concurrent Writes**: Different sentences can be written concurrently, same sentence gets locked once one user starts writing. When one user exits (ETIRW), the other can write. If different sentences are being written, the user who does ETIRW first will commit the changes of the other user also who is in the process of writing
4. **Write Semantics**: Word-level modifications within a sentence, with 0-based indexing for sentence and 1 based for word index
5. **Backup Strategy**: One backup per file for UNDO (single-level undo only)
6. **Sentence Delimiters**: Period (.), exclamation mark (!), and question mark (?) are sentence delimiters, even if appearing mid-word (e.g., "e.g." creates multiple sentences)
7. **Delimiter Processing**: Delimiters are processed immediately upon word insertion, not deferred until ETIRW. When a word containing a delimiter is added, the sentence is immediately split and reparsed
8. **Empty Files**: Files can be created empty and populated later via WRITE commands
9. **File Creation Location**: New files are created on the SS with the least number of existing files (load balancing)
10. **Case Sensitivity**: Filenames are case-sensitive (report.txt ≠ Report.txt)

### Storage Server Assumptions
1. **Storage Path**: Each SS manages its own storage directory (default: `./storage`)
2. **File Persistence**: Files saved to disk immediately after modifications. Access control lists (ACLs) and user data persist across sessions even if users disconnect and reconnect
3. **Registration**: SS must register with NM before accepting client requests
4. **Replication**: Files replicated to 2-3 SS (if available), but only one primary SS stores writes in a round-robin fashion
5. **IP Address**: Auto-detection of network IP (not 127.0.0.1 for distributed setup) using `getifaddrs()` or manual specification
6. **Metadata Storage**: File metadata (owner, timestamps, permissions) stored in `.metadata/` subdirectory as `.meta` files
7. **Checkpoint Storage**: Checkpoints stored as separate files with naming pattern: `<filename>.checkpoint_<tag>`
8. **Backup Files**: UNDO backups stored with `.backup` extension in same directory
9. **Storage Server ID**: Each SS must have a unique identifier (e.g., SS1, SS2) provided at startup
10. **Dynamic Registration**: New SS can join the system at any time after initial startup by connecting to NM

### Name Server Assumptions
1. **Single NM**: Only one Name Server instance (no NM replication) - req document explicitly states "event of Name Server failure is out of scope"
2. **Centralized Routing**: NM maintains all file-to-SS mappings
3. **Access Control**: NM enforces all permission checks before routing requests
4. **Heartbeat**: 10-second interval for SS health checks
5. **Failure Threshold**: 3 consecutive failed heartbeats mark SS as failed
6. **ACL Persistence**: ACLs persisted to disk in `name_server/.acl_data` file, loaded on NM startup, saved after every ADDACCESS/REMACCESS operation
7. **User Registration**: Usernames registered on first client connection, stored until client disconnects. If same username reconnects, the existing entry is reused (no duplicates)
8. **EXEC Execution**: Shell command execution happens on the Name Server, not Storage Server or Client
9. **Default Ports**: NM listens on port 8080 for SS connections and port 9090 for client connections (configurable via command-line)
10. **File Location Mapping**: NM maintains in-memory hash table and trie for O(1) and O(m) file lookups respectively

### Client Assumptions
1. **Username Uniqueness**: Each username must be unique across all connected clients
2. **Session Management**: One session per client connection. Username provided at connection time
3. **Command Format**: Case-insensitive commands, space-separated arguments
4. **Write Session**: Must use `ETIRW` to commit write changes (WRITE spelled backward)
5. **Direct SS Connection**: Client connects directly to SS for READ/WRITE/STREAM operations after receiving SS address from NM
6. **Blocking I/O**: Client operations are synchronous and blocking (no async operations)
7. **Username Prompt**: Username requested upon client startup, before any file operations
8. **Stream Delay**: 0.1 second delay between words during STREAM operation
9. **Error Display**: All error messages displayed to user with descriptive error codes
10. **Connection Handling**: Client gracefully handles SS disconnections mid-operation (e.g., during STREAM)

### Write Operation Assumptions
1. **Shadow Buffer**: Changes staged in shadow buffer before commit, not visible to other users until ETIRW
2. **Word Index**: 0-based indexing for word positions within sentences
3. **Sentence Index**: 0-based indexing for sentence positions within files
4. **Multiple Writes**: Multiple word updates can be made in a single WRITE session before ETIRW
5. **Word Insertion**: Inserting at index N shifts subsequent words to the right
6. **Delimiter Handling**: If inserted content contains delimiters (. ! ?), sentences are immediately split and sentence indices update
7. **Out-of-Range Handling**: Negative word/sentence indices or indices beyond file bounds result in error
8. **Write Lock Duration**: Sentence lock held from WRITE command until ETIRW, or until client disconnects
9. **Lock Granularity**: Only the specific sentence being written is locked, not the entire file
10. **Concurrent ETIRW**: If multiple users write different sentences and ETIRW simultaneously, changes are serialized and all committed

### Concurrency Assumptions
1. **Read-Write Locks**: File-level read-write locks allow multiple readers OR single writer at file level
2. **Sentence-Level Locks**: Per-sentence mutexes allow concurrent writes to different sentences in same file
3. **Lock Fairness**: No guaranteed ordering for lock acquisition (OS scheduler determines order)
4. **Deadlock Prevention**: Single lock acquisition order prevents deadlocks
5. **Thread Safety**: All shared data structures protected by appropriate mutexes/locks

### Replication Assumptions
1. **Replication Factor**: System aims for 2-3 replicas per file, depending on number of available SS
2. **Primary Copy**: One SS designated as primary for each file, handles all write operations
3. **Asynchronous Replication**: Writes to replicas happen asynchronously, NM does not wait for replica ACK before responding to client
4. **Replica Selection**: NM chooses replica SS based on load balancing (least number of files)
5. **Failure Handling**: On primary SS failure, NM automatically promotes a replica to primary
6. **Recovery Sync**: When failed SS rejoins, it re-registers and syncs missing files from replicas
7. **Write Propagation**: Only committed writes (after ETIRW) are replicated to backup SS

### Checkpoint Assumptions
1. **Checkpoint Format**: Checkpoints are complete file snapshots, not incremental diffs
2. **Checkpoint Naming**: Checkpoints stored with `.checkpoint_<tag>` suffix
3. **Tag Uniqueness**: Checkpoint tags must be unique per file (duplicate tags overwrite previous checkpoint)
4. **Checkpoint Access**: Only file owner and users with read access can view checkpoints
5. **REVERT Operation**: Reverts entire file to checkpoint state, discarding all changes since checkpoint creation
6. **Checkpoint Persistence**: Checkpoints persist across SS restarts

### Access Request Assumptions
1. **Request Queue**: Pending access requests stored in NM until owner approves/denies
2. **Owner Notification**: No push notification to owner; owner must use LISTREQUESTS to view pending requests
3. **Request Expiration**: Requests remain pending indefinitely until explicitly approved/denied
4. **Duplicate Requests**: Multiple requests for same file by same user allowed (stored as separate entries)
5. **Auto-Grant**: No auto-grant mechanism; owner must explicitly approve every request

### Error Handling Assumptions
1. **Universal Error Codes**: Consistent error codes used across all components (NM, SS, Client)
2. **Graceful Degradation**: System continues operating even if some SS fail
3. **Connection Errors**: Network errors result in operation failure with appropriate error message
4. **Resource Errors**: File not found, permission denied, etc. return specific error codes
5. **Timeout Handling**: No explicit timeout mechanism; operations block until completion or connection failure

### Logging Assumptions
1. **Log Files**: NM logs to `nm_logs.txt`, each SS logs to `ss_logs.txt` in its storage directory
2. **Log Format**: Timestamp, log level, operation details, IP/port information
3. **Log Persistence**: Logs appended to existing log files, not overwritten on restart
4. **Log Rotation**: No automatic log rotation; logs grow indefinitely
5. **Console Output**: NM displays relevant status messages to terminal in addition to file logging

### Search & Cache Assumptions
1. **Hash Table Size**: Fixed-size hash table (e.g., 1000 buckets) with chaining for collisions
2. **Trie Structure**: 256-ary trie for ASCII characters
3. **LRU Cache Size**: 50-entry LRU cache for recent file lookups
4. **Cache Invalidation**: Cache entries invalidated when files deleted or SS fails
5. **Search Commands**: SEARCH command uses trie for prefix matching, returns all matching filenames

total macros defined
1. #define MAX_FILES 1000
2. #define MAX_WORDS_PER_SENTENCE 100
3. #define MAX_SENTENCES 1000
4. #define WORD_SIZE 256
5. #define MAX_PATH 512
6. #define MAX_STORAGE_SERVERS 50
7. #define MAX_CLIENTS 100
8. #define MAX_FILES 1000
9. #define MAX_USERS 100


---

## 🚀 Building and Running

### Prerequisites
- GCC compiler with pthread support
- Linux/Unix environment
- Python 3.x (for testing framework)
- Make utility

### Step 1: Build the Project

```bash
cd TJ/
make clean && make
```

**Expected Output:**
```
gcc -Wall -Wextra -pthread -g -c name_server/name_server.c -o name_server/name_server.o
gcc -Wall -Wextra -pthread -g -c common/protocol.c -o common/protocol.o
gcc -Wall -Wextra -pthread -g -c common/utils.c -o common/utils.o
gcc -Wall -Wextra -pthread -g -o nm name_server/nm_main.o name_server/name_server.o common/protocol.o common/utils.o
gcc -Wall -Wextra -pthread -g -o ss storage_server/ss_main.o storage_server/storage_server.o common/protocol.o common/utils.o
gcc -Wall -Wextra -pthread -g -o client_app client/client_main.o client/client.o common/protocol.o common/utils.o
```

**Executables Created:**
- `nm` - Name Server
- `ss` - Storage Server
- `client_app` - Client application

---

### Step 2: Start the Name Server

**Terminal 1:**
```bash
./nm [ss_port] [client_port]
```

**Example:**
```bash
./nm 8080 9090
```

**Output:**
```
=================================================
         Docs++ Name Server Starting            
=================================================
Storage Server Port: 8080
Client Port:         9090
=================================================

Name Server is running. Press Ctrl+C to stop.
```

**Default Ports:**
- `ss_port`: 8080 (for Storage Server connections)
- `client_port`: 9090 (for Client connections)

---

### Step 3: Start Storage Server(s)

**Terminal 2:**
```bash
./ss <ss_id> <ip|auto> <nm_port> <client_port> <nm_ip> <nm_connect_port> [storage_path]
```

**Example (Storage Server 1):**
```bash
./ss SS1 auto 8081 9091 127.0.0.1 8080 ./storage_ss1
```

**Example (Storage Server 2):**
```bash
./ss SS2 auto 8082 9092 127.0.0.1 8080 ./storage_ss2
```

**Parameters:**
- `ss_id`: Unique identifier (e.g., SS1, SS2)
- `ip`: IP address or `auto` for auto-detection
- `nm_port`: Port for NM communication (unique per SS)
- `client_port`: Port for client connections (unique per SS)
- `nm_ip`: Name Server IP address
- `nm_connect_port`: Name Server's listening port for SS (8080)
- `storage_path`: Directory to store files (default: `./storage`)

**Output:**
```
=================================================
      Docs++ Storage Server Starting             
=================================================
SS ID:            SS1
IP Address:       192.168.1.100
NM Port:          8081
Client Port:      9091
Storage Path:     ./storage_ss1
Name Server:      127.0.0.1:8080
=================================================

Auto-detected IP address: 192.168.1.100
Connected to Name Server at 127.0.0.1:8080
Registration successful!
Storage Server is running. Press Ctrl+C to stop.
```

**Note:** Start at least 2-3 Storage Servers for replication testing.

---

### Step 4: Start Client(s)

**Terminal 4:**
```bash
./client_app [nm_ip] [nm_port]
```

**Example:**
```bash
./client_app 127.0.0.1 9090
```

**Output:**
```
╔══════════════════════════════════════════════════════════════════════╗
║                                                                      ║
║              ██████╗  ██████╗  ██████╗███████╗   ██╗    ██╗        ║
║              ██╔══██╗██╔═══██╗██╔════╝██╔════╝ ██╗██║  ██╔╝        ║
║              ██║  ██║██║   ██║██║     ███████╗██╔╝███████╔╝         ║
║              ██║  ██║██║   ██║██║     ╚════██║╚═╝ ██╔══██╗          ║
║              ██████╔╝╚██████╔╝╚██████╗███████║   ██║  ██║          ║
║              ╚═════╝  ╚═════╝  ╚═════╝╚══════╝   ╚═╝  ╚═╝          ║
║                                                                      ║
║              Distributed Collaborative File System                   ║
║                                                                      ║
╚══════════════════════════════════════════════════════════════════════╝

🔌 Connecting to Name Server at 127.0.0.1:9090...
✅ Connected successfully!

👤 Enter your username: alice

╔══════════════════════════════════════════════════════════════════════╗
║                                                                      ║
║           🌟  Welcome to Docs++ Distributed File System  🌟          ║
║                                                                      ║
║  Connected as: alice                                                 ║
║                                                                      ║
╚══════════════════════════════════════════════════════════════════════╝

alice@docs++> 
```

**Default Connection:**
- `nm_ip`: 127.0.0.1 (localhost)
- `nm_port`: 9090

---

## 📚 Commands Reference

### Basic File Operations

| Command | Format | Description | Example |
|---------|--------|-------------|---------|
| **CREATE** | `CREATE <filename>` | Create a new file | `CREATE report.txt` |
| **VIEW** | `VIEW [flags]` | List files<br>Flags: `-a` (all), `-l` (detailed), `-al` (both) | `VIEW -al` |
| **READ** | `READ <filename>` | Read file contents | `READ report.txt` |
| **WRITE** | `WRITE <filename> <sentence_no>` | Write to sentence (0-indexed) | `WRITE report.txt 0` |
| **DELETE** | `DELETE <filename>` | Delete file (owner only) | `DELETE report.txt` |
| **UNDO** | `UNDO <filename>` | Revert last change | `UNDO report.txt` |
| **INFO** | `INFO <filename>` | Get file metadata | `INFO report.txt` |
| **STREAM** | `STREAM <filename>` | Stream file word-by-word | `STREAM report.txt` |

### Write Command Details

After issuing `WRITE report.txt 0`, enter word modifications:

```
Write mode: Enter word modifications (format: <word_index> <content>)
Enter 'ETIRW' to commit changes

Client: 0 Hello
Client: 1 World
Client: ETIRW
```

- `<word_index>`: 0-based word position in the sentence
- `<content>`: New word content
- `ETIRW`: Commits all changes (WRITE spelled backward)

---

### Access Control

| Command | Format | Description | Example |
|---------|--------|-------------|---------|
| **ADDACCESS** | `ADDACCESS -R/-W <file> <user>` | Grant read/write access | `ADDACCESS -R report.txt bob` |
| **REMACCESS** | `REMACCESS <file> <user>` | Remove access | `REMACCESS report.txt bob` |
| **LIST** | `LIST` | List all users | `LIST` |

**Flags:**
- `-R`: Read permission
- `-W`: Write permission (includes read)

---

### Hierarchical Folders (Bonus)

| Command | Format | Description | Example |
|---------|--------|-------------|---------|
| **CREATEFOLDER** | `CREATEFOLDER <path>` | Create folder | `CREATEFOLDER docs/2024` |
| **MOVE** | `MOVE <src> <dest>` | Move file to folder | `MOVE report.txt docs/2024/` |
| **VIEWFOLDER** | `VIEWFOLDER <path>` | View folder contents | `VIEWFOLDER docs` |

---

### Checkpoints (Bonus)

| Command | Format | Description | Example |
|---------|--------|-------------|---------|
| **CHECKPOINT** | `CHECKPOINT <file> <tag>` | Create checkpoint | `CHECKPOINT report.txt v1.0` |
| **VIEWCHECKPOINT** | `VIEWCHECKPOINT <file> <tag>` | View checkpoint | `VIEWCHECKPOINT report.txt v1.0` |
| **REVERT** | `REVERT <file> <tag>` | Restore to checkpoint | `REVERT report.txt v1.0` |
| **LISTCHECKPOINTS** | `LISTCHECKPOINTS <file>` | List checkpoints | `LISTCHECKPOINTS report.txt` |

---

### Access Requests (Bonus)

| Command | Format | Description | Example |
|---------|--------|-------------|---------|
| **REQUESTACCESS** | `REQUESTACCESS -R/-W <file>` | Request access | `REQUESTACCESS -R report.txt` |
| **APPROVEACCESS** | `APPROVEACCESS <file> <user>` | Approve request | `APPROVEACCESS report.txt bob` |
| **DENYACCESS** | `DENYACCESS <file> <user>` | Deny request | `DENYACCESS report.txt bob` |
| **LISTREQUESTS** | `LISTREQUESTS` | List pending requests | `LISTREQUESTS` |

---

### Other Commands

| Command | Format | Description | Example |
|---------|--------|-------------|---------|
| **EXEC** | `EXEC <filename>` | Execute as shell script | `EXEC script.sh` |
| **HELP** | `HELP` | Show help menu | `HELP` |
| **EXIT** | `EXIT` or `QUIT` | Quit client | `EXIT` |

---



## 🔧 Technical Details

### Message Protocol

All communication uses a custom binary protocol defined in `protocol.h`:

```c
typedef struct {
    MessageType type;          // Command type
    char username[64];         // Sender username
    char filename[256];        // Target file
    uint32_t data_length;      // Payload length
} MessageHeader;

typedef struct {
    MessageHeader header;
    char data[MAX_BUFFER_SIZE]; // Payload
} Message;
```

**Message Types:** 80+ defined types including:
- Client operations: `MSG_CREATE_FILE`, `MSG_READ_FILE`, `MSG_WRITE_FILE`
- NM routing: `MSG_SS_ADDRESS`, `MSG_FILE_LIST`
- SS operations: `MSG_SS_REGISTER`, `MSG_SS_ACK`
- Direct SS: `MSG_CLIENT_READ`, `MSG_DATA_PACKET`
- Bonus features: `MSG_CHECKPOINT`, `MSG_REQUEST_ACCESS`, `MSG_CREATE_FOLDER`

---

### Data Structures

#### File Storage (Storage Server)
```c
typedef struct {
    char filename[MAX_FILENAME];
    char owner[MAX_USERNAME];
    Sentence *sentences;           // Array of sentences
    int sentence_count;
    pthread_rwlock_t file_rwlock;  // RW lock
} FileData;

typedef struct {
    Word *words;                    // Array of words
    int word_count;
    char delimiter;                 // '.', '!', '?'
    pthread_mutex_t sentence_mutex; // Per-sentence lock
    Word *shadow_words;             // Staging area
    int locked_by_client;           // Lock holder
} Sentence;
```

#### Name Server Indexing
```c
// Hash Table: O(1) lookup
typedef struct {
    char key[MAX_FILENAME];
    int ss_index;
    HashEntry *next;  // Chaining for collisions
} HashEntry;

// Trie: O(m) prefix search
typedef struct TrieNode {
    char character;
    struct TrieNode *children[256];
    int is_end_of_word;
    int ss_index;
} TrieNode;

// LRU Cache: 50-entry cache
typedef struct {
    char filename[MAX_FILENAME];
    int ss_index;
    time_t last_access;
    int is_valid;
} CacheEntry;
```

---

### Concurrency Control

#### File-Level Locks
- **Read-Write Lock**: `pthread_rwlock_t`
- Multiple readers OR single writer
- Prevents data races at file level

#### Sentence-Level Locks
- **Mutex Lock**: `pthread_mutex_t` per sentence
- Allows concurrent writes to different sentences
- Shadow buffer for uncommitted changes

#### Global Locks
- `ss_mutex`: Storage server list
- `client_mutex`: Client list
- `file_mutex`: File location map
- `acl_mutex`: Access control lists
- `checkpoint_mutex`: Checkpoint data

---

### Replication Strategy

1. **Primary-Copy Replication**
   - One SS designated as primary for each file
   - 1-2 additional replicas on other SS
   
2. **Asynchronous Replication**
   - NM coordinates replication after primary write
   - Background thread handles replication queue
   
3. **Failure Handling**
   - Heartbeat every 10 seconds
   - 3 consecutive failures → SS marked failed
   - Automatic failover to replica SS
   
4. **Recovery**
   - Failed SS can rejoin cluster
   - Re-registration with NM
   - Sync missing files from replicas

---

## 👥 Team Contributions

### Salvik's Part

- Backup set up 
- Debugging help
- README
- Search and Cache
- Checkpoints (CREATECHECKPOINT, REVERT, LISTCHECKPOINTS)
- EXEC file
- Persistence


### Tejasvini's Part
-  Name Server initialization and core architecture
- Storage Server registration and management
- Message protocol design and serialization
- Logging infrastructure
-  Client registration and basic commands (CREATE, VIEW, READ, DELETE)
- Access Control Lists (ACLs) and permissions
- Sentence-level concurrent writes with locking
- WRITE command with shadow buffer mechanism
- UNDO functionality with file backups
- Advanced commands: INFO, STREAM, LIST
-  **Bonus Features:**
  - Hierarchical Folders (CREATEFOLDER, MOVE, VIEWFOLDER)
  - Checkpoints (VIEWCHECKPOINT)
  - Request Access (REQUESTACCESS, APPROVE, DENY, LISTREQUESTS)
- Efficient Search: Hash tables, Tries, LRU Cache
- Fault Tolerance: Replication, heartbeat, failure detection, recovery
- Comprehensive test framework (39+ tests)

---

## 📊 Performance Characteristics

### Search Efficiency
- **Hash Table Lookup**: O(1) average case
- **Trie Prefix Search**: O(m) where m = pattern length
- **LRU Cache Hit**: O(1)
- **Cache Miss**: Falls back to hash/trie

### Concurrency
- **Concurrent Reads**: Unlimited (read lock)
- **Concurrent Writes**: Per-sentence parallelism
- **Lock Contention**: Minimized with fine-grained locking

### Scalability
- **Storage Servers**: Up to 50 SS supported
- **Clients**: Up to 100 concurrent clients
- **Files**: 1000+ files per SS
- **Replication Factor**: 2-3x (configurable)

---

## � Implementation Details

### Message Protocol & Communication

**Binary Protocol Format:**
All messages follow a custom binary protocol with header + payload structure:
- `MessageType`: Enum identifying the operation (80+ types)
- `username[64]`: Sender identification
- `filename[256]`: Target file path
- `data_length`: Payload size
- `data[MAX_BUFFER_SIZE]`: Actual payload (8192 bytes)

**TCP Message Boundary Handling:**
TCP can bundle multiple messages in a single `recv()` call. The client implements buffer accumulation with a `leftover_buffer` to properly parse message boundaries across `recv()` operations. This prevents garbage data mixing (e.g., "47|0|||IAM 47|0|||GOOD") during STREAM operations.

### File Storage Architecture

**On-Disk Structure:**
```
storage_ss1/
├── file.txt                     # File content
├── .metadata/file.txt.meta      # Owner, timestamps
├── file.txt.backup              # UNDO backup
├── file.txt.checkpoint_v1.0     # Checkpoint snapshot
└── ss_logs.txt                  # Operations log
```

**In-Memory Representation:**
- Files stored as arrays of Sentence structures
- Each Sentence contains array of Word structures
- Delimiters (. ! ?) stored per sentence
- Shadow buffer (staging area) for uncommitted writes

### WRITE Operation Mechanics

**Word-Level Granularity:**
Users specify `<word_index> <content>` to modify specific words within a sentence. The system uses 0-based indexing for both sentences and words.

**Immediate Delimiter Processing:**
When a word containing a delimiter (. ! ?) is inserted, the sentence is **immediately** split and the file is reparsed. This is NOT deferred until ETIRW. For example:
```
WRITE a.txt 0
0 hello!         # Immediately creates sentence "hello!"
1 wassup         # Appends to next sentence
ETIRW
```
Result: Two sentences: "hello!" and "wassup"

**Shadow Buffer Mechanism:**
- All word modifications staged in `shadow_words` array
- Changes invisible to other users until ETIRW
- On ETIRW: shadow buffer copied to live buffer, file written to disk
- Provides atomicity - all changes committed together or not at all

### Concurrency Implementation

**Multi-Level Locking Strategy:**
1. **File-level RW lock** (`pthread_rwlock_t`): Multiple readers OR single writer
2. **Sentence-level mutex**: Each sentence independently lockable
3. **Global mutexes**: Protect shared NM data structures (SS list, client list, ACL, etc.)

**Concurrent Write Scenario:**
- User A writes sentence 0, User B writes sentence 1 → Both proceed concurrently
- User A writes sentence 0, User C tries to write sentence 0 → User C blocked
- If User A (sentence 0) and User B (sentence 1) both ETIRW, User A's commit includes User B's changes if User A commits first

### Name Server Indexing

**Three-Tier Search:**
1. **LRU Cache** (50 entries): O(1) lookup for recently accessed files
2. **Hash Table** (1000 buckets, chaining): O(1) average case
3. **Trie** (256-ary, ASCII): O(m) prefix search for SEARCH command

Cache hit rate typically 70-80% for realistic workloads.

### ACL Persistence

**Storage Format** (`name_server/.acl_data`):
```
<acl_count>
<filename> <entry_count>
<username> <permission_int>
...
```

**Operations:**
- `load_acl_from_disk()`: Called on NM startup
- `save_acl_to_disk()`: Called after every ADDACCESS/REMACCESS

**User Reconnection:**
When a user disconnects and reconnects with the same username, the system reuses the existing client entry (updates socket, sets active flag) rather than creating a duplicate. This preserves ACL permissions across sessions and prevents duplicate usernames in LIST command.

### Checkpoint Implementation

**CHECKPOINT:** Creates full file snapshot as `<filename>.checkpoint_<tag>`

**VIEWCHECKPOINT:** 
- Reads checkpoint file **directly from disk** (not from in-memory structures)
- Uses `memset()` to clear response buffer before reading
- Prevents garbage data like "37|0|||Checkpoint created successfully" appearing instead of actual content

**REVERT:** Replaces current file content with checkpoint content

### STREAM Implementation

**Flow:**
1. Client requests STREAM from NM
2. NM returns SS address
3. Client connects directly to SS
4. SS sends file word-by-word with messages
5. Client parses messages, displays words with 0.1s delay (`usleep(100000)`)

**Buffer Accumulation:** Client maintains `leftover_buffer` to handle TCP message bundling, ensuring clean word-by-word display without protocol frames mixing with data.

### EXEC Implementation

**Execution Location:** Commands executed on **Name Server**, not Storage Server or Client.

**Flow:**
1. Client sends EXEC request to NM
2. NM fetches file content from SS
3. NM executes content as shell commands using `popen()` or `system()`
4. NM captures stdout/stderr
5. NM sends output back to client

### Replication Strategy

**Asynchronous Replication:**
- Primary SS handles all writes
- NM coordinates replication to 1-2 backup SS
- Write acknowledged to client before replicas updated (async)
- Only committed writes (after ETIRW) replicated

**Round-Robin Write Distribution:**
When multiple files exist on multiple SS, writes are distributed round-robin across primary copies on different SS for load balancing.

### Fault Tolerance

**Heartbeat Mechanism:**
- NM sends heartbeat to each SS every 10 seconds
- SS responds with ACK
- 3 consecutive failures → SS marked failed
- Automatic failover to replica SS

**Recovery:**
- Failed SS can rejoin by re-registering with NM
- SS re-scans storage directory
- NM updates file mappings
- SS marked active again

### Error Handling

**Universal Error Codes:** Consistent across all components (0=success, 1=not found, 2=permission denied, 3=already exists, 4=invalid operation, 5=SS unavailable, 6=index out of range, 7=locked, 8=username taken, 9=network error, 10=internal error).

### Logging

**Log Files:**
- `name_server/nm_logs.txt`: All NM operations
- `storage_ss1/ss_logs.txt`: SS operations (per SS)

**Format:** Timestamp, log level, operation, IP/port, username, file, status

**Persistence:** Logs appended, never overwritten (no rotation)

---

## �🐛 Known Limitations

1. **Single Name Server**: No NM replication (single point of failure) - explicitly stated as out of scope in requirements
2. **Synchronous Client Operations**: Blocking I/O (no async client)
3. **Single-Level Undo**: Only one level of undo supported (requirements specify this)
4. **Limited Metadata**: Basic timestamps only (no full versioning)
5. **No Encryption**: Data transmitted in plaintext
6. **Fixed Message Size**: MAX_BUFFER_SIZE = 8192 bytes
7. **No Command Validation**: EXEC executes any shell command without safety checks (assumes trusted users)
8. **Period-Based Delimiting**: Every period creates new sentence, even in "e.g." or URLs (per requirements)
9. **No Timeout Mechanism**: Operations block indefinitely until completion or connection failure
10. **No Log Rotation**: Log files grow indefinitely

---

## 📖 References

- POSIX Threads (pthreads) documentation
- Distributed Systems: Concepts and Design (Coulouris et al.)
- Unix Network Programming (Stevens)
- Operating Systems: Three Easy Pieces (OSTEP)

---

## 📄 License

This project is submitted as part of coursework for Operating Systems and Networks.  
**Team**: QuantumPackets  
**Course**: OSN Course Project  
**Year**: 2024-2025

---

## 🙏 Acknowledgments

Special thanks to:
- Course instructors for project specifications
- Teaching assistants for clarifications
- Open-source documentation for socket programming and threading

---

## 📞 Contact

For questions or issues, please contact the team through the course GitHub repository.
