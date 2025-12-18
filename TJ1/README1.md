# Docs++ - Distributed Collaborative File System

A distributed file system implementation in C with support for concurrent reads/writes, access control, and real-time collaboration.

## Project Structure

```
course_project/
├── common/              # Shared protocol and utility code
│   ├── protocol.h/c    # Message definitions and serialization
│   └── utils.h/c       # Logging and utility functions
├── name_server/         # Name Server (Coordinator)
│   ├── name_server.h/c # Core NM implementation
│   ├── nm_main.c       # NM entry point
│   └── nm_logs.txt     # NM logs (generated)
├── storage_server/      # Storage Server (File storage)
│   ├── storage_server.h/c
│   ├── ss_main.c
│   └── storage_*/      # Storage directories (generated)
├── client/              # Client application
│   ├── client.h/c
│   └── client_main.c
├── Makefile
└── README.md
```

## Work Division

### Salvik's Part (Phase 1 & 2)
- ✅ **Core Networking**: TCP socket setup for NM, SS, and Client
- ✅ **Initialization**: Registration protocols for SS and Client with NM
- ✅ **Base Data Structures**: File location mappings, user registry
- ✅ **Basic Commands**: CREATE, VIEW, READ, DELETE implementations
- ✅ **Direct SS Connection**: Client-to-SS communication for file operations

### Tejasvini's Part (Phase 2)
- ✅ **Write Lock & Concurrency**: Per-sentence locking at NM level
- ✅ **Temporary Swap Files**: Safe write operations with commit
- ✅ **Undo Functionality**: Single-level undo with file backups
- ✅ **Access Control**: ADDACCESS, REMACCESS, permission verification
- ✅ **Metadata & Logging**: INFO command, structured logging with timestamps
- ✅ **Advanced Commands**: STREAM, LIST, EXEC (partial implementations)

### Phase 3 (Not Yet Implemented - To be decided jointly)
- ⏳ STREAM word-by-word implementation
- ⏳ EXEC command with proper execution at NM
- ⏳ Search optimization (Trie/HashMap)
- ⏳ Caching of recent lookups
- ⏳ Bonus features (folders, checkpoints, fault tolerance)

## Compilation

```bash
# Compile all components
make all

# Or compile individually
make name_server
make storage_server
make client

# Clean build artifacts
make clean

# Setup storage directories
make setup
```

## Running the System

### Step 1: Start the Name Server

```bash
./nm <ss_port> <client_port>

# Example:
./nm 8080 9090
```

**Expected Output:**
```
=================================================
         Docs++ Name Server Starting            
=================================================
Storage Server Port: 8080
Client Port:         9090
=================================================

Name Server is running. Press Ctrl+C to stop.
```

### Step 2: Start Storage Server(s)

Open a new terminal for each storage server:

```bash
./ss <ss_id> <ip> <nm_port> <client_port> <nm_ip> <nm_connect_port> [storage_path]

# Example for SS1:
./ss SS1 127.0.0.1 8081 9081 127.0.0.1 8080 ./storage_ss1

# Example for SS2 (optional):
./ss SS2 127.0.0.1 8082 9082 127.0.0.1 8080 ./storage_ss2
```

**Expected Output:**
```
=================================================
      Docs++ Storage Server Starting             
=================================================
SS ID:            SS1
IP Address:       127.0.0.1
NM Port:          8081
Client Port:      9081
Storage Path:     ./storage_ss1
=================================================
Connecting to NM: 127.0.0.1:8080
=================================================

Successfully connected to Name Server!

Storage Server is running. Press Ctrl+C to stop.
```

### Step 3: Start Client(s)

Open new terminal(s) for clients:

```bash
./client_app <nm_ip> <nm_port>

# Example:
./client_app 127.0.0.1 9090
```

**Expected Output:**
```
=================================================
        Docs++ Collaborative File System         
=================================================

Connecting to Name Server at 127.0.0.1:9090...
Connected successfully!

Enter your username: user1
Welcome user1!

=== Docs++ Client Commands ===
[... help menu ...]

user1@docs++> 
```

## Testing Scenarios

### Test 1: Basic File Operations

```bash
# Terminal 1: Start NM
./nm 8080 9090

# Terminal 2: Start SS
./ss SS1 127.0.0.1 8081 9081 127.0.0.1 8080 ./storage_ss1

# Terminal 3: Client (user1)
./client_app 127.0.0.1 9090
# Enter username: user1

user1@docs++> CREATE test.txt
File 'test.txt' created successfully!

user1@docs++> VIEW
--> test.txt

user1@docs++> READ test.txt
--- File Content: test.txt ---
(empty file)
--- End of File ---

user1@docs++> DELETE test.txt
File 'test.txt' deleted successfully!
```

### Test 2: Concurrent Access & Permissions

```bash
# Terminal 3: Client 1 (user1)
user1@docs++> CREATE shared.txt
File 'shared.txt' created successfully!

user1@docs++> ADDACCESS -R shared.txt user2
Access granted successfully!

# Terminal 4: Client 2 (user2)
./client_app 127.0.0.1 9090
# Enter username: user2

user2@docs++> VIEW
--> shared.txt

user2@docs++> READ shared.txt
(should work - has read access)

user2@docs++> WRITE shared.txt 0
ERROR: Permission denied
(should fail - no write access)

# Back to user1
user1@docs++> ADDACCESS -W shared.txt user2
Access granted successfully!

# Now user2 can write
user2@docs++> WRITE shared.txt 0
Write mode: Enter word modifications...
Client: 1 Hello from user2
Client: ETIRW
Write Successful!
```

### Test 3: Write Operations with Sentence Locking

```bash
user1@docs++> CREATE doc.txt
File 'doc.txt' created successfully!

user1@docs++> WRITE doc.txt 0
Write mode: Enter word modifications...
Client: 1 This is sentence one
Client: ETIRW
Write Successful!

user1@docs++> READ doc.txt
--- File Content: doc.txt ---
This is sentence one
--- End of File ---

user1@docs++> WRITE doc.txt 0
Client: 5 with more words
Client: ETIRW
Write Successful!

user1@docs++> READ doc.txt
This is sentence one with more words
```

### Test 4: UNDO Functionality

```bash
user1@docs++> CREATE undo_test.txt
File 'undo_test.txt' created successfully!

user1@docs++> WRITE undo_test.txt 0
Client: 1 Original content
Client: ETIRW
Write Successful!

user1@docs++> READ undo_test.txt
Original content

user1@docs++> WRITE undo_test.txt 0
Client: 2 Modified content
Client: ETIRW
Write Successful!

user1@docs++> READ undo_test.txt
Original Modified content

user1@docs++> UNDO undo_test.txt
Undo Successful!

user1@docs++> READ undo_test.txt
Original content
```

### Test 5: Access Control & User Management

```bash
user1@docs++> LIST
--- Registered Users ---
--> user1
--> user2

user1@docs++> INFO shared.txt
--- File Information: shared.txt ---
--> File: shared.txt
--> Owner: user1
--> Created: 2025-11-02 10:30:00
--> Last Modified: 2025-11-02 10:35:00
--> Access: user1 (RW), user2 (RW)

user1@docs++> REMACCESS shared.txt user2
Access removed successfully!
```

## Architecture Overview

### Message Flow

```
1. Client Registration:
   Client → NM: MSG_CLIENT_REGISTER
   NM → Client: MSG_SUCCESS

2. File Creation:
   Client → NM: MSG_CREATE_FILE
   NM → SS: MSG_SS_CREATE
   SS → NM: MSG_SS_ACK
   NM → Client: MSG_RESPONSE

3. File Read (Direct Connection):
   Client → NM: MSG_READ_FILE
   NM → Client: MSG_SS_ADDRESS (contains SS IP:Port)
   Client → SS: MSG_CLIENT_READ (direct connection)
   SS → Client: file content + MSG_STOP_PACKET
   Client closes SS connection
   
4. File Write (Direct Connection):
   Client → NM: MSG_WRITE_FILE
   NM checks permissions, acquires sentence lock
   NM → Client: MSG_SS_ADDRESS
   Client → SS: MSG_CLIENT_WRITE (multiple times)
   Client → SS: MSG_STOP_PACKET (COMMIT)
   SS creates backup, commits write
   NM releases sentence lock
```

### Key Design Decisions

1. **Sentence Structure**: Files stored as JSON-based sentence/word arrays for easy manipulation
2. **Locking**: Per-sentence locks at NM level (not file-level) for concurrency
3. **Direct Connection**: Clients connect directly to SS for READ/WRITE/STREAM to reduce NM load
4. **Backup**: Single-level undo using in-memory backup before each write
5. **Access Control**: ACL maintained at NM, checked before every operation

## Known Limitations (Phase 1 & 2)

1. **WRITE Command**: Sentence delimiter handling (., !, ?) needs testing for edge cases
2. **STREAM**: Word-by-word streaming with 0.1s delay not fully implemented
3. **EXEC**: Execution at NM not implemented
4. **INFO**: Metadata partially implemented (needs SS integration)
5. **Persistence**: File metadata not persisted to disk on restart
6. **Search**: Currently O(N) - needs optimization with Trie/HashMap
7. **Direct SS Read**: Placeholder implementation, needs proper file reading from SS

## Logging

Logs are generated in the following locations:
- **Name Server**: `name_server/nm_logs.txt`
- **Storage Server**: `<storage_path>/ss_logs.txt`

Log format:
```
[2025-11-02 10:30:45] [COMPONENT_NAME] [LEVEL] message
```

## Error Codes

- `ERR_FILE_NOT_FOUND`: File does not exist
- `ERR_FILE_EXISTS`: File already exists
- `ERR_PERMISSION_DENIED`: User lacks required permission
- `ERR_INVALID_SENTENCE`: Sentence index out of range
- `ERR_SENTENCE_LOCKED`: Sentence locked by another user
- `ERR_SS_UNAVAILABLE`: No storage server available

## Comments for Integration

All of **Tejasvini's code sections** are marked with:
```c
// ============ TEJASVINI'S PART: Description ============
... code ...
// ============ END TEJASVINI'S PART ============
```

This makes it easy to identify and integrate if Salvik completes his part separately.

## Next Steps (Phase 3)

1. Complete direct SS read/write/stream implementations
2. Add proper EXEC command execution at NM
3. Implement efficient search with Trie/HashMap
4. Add caching for recent file lookups
5. Test concurrent writes to same file from multiple clients
6. Add comprehensive error handling for network failures
7. Implement file metadata persistence
8. (Bonus) Add hierarchical folder structure
9. (Bonus) Add checkpointing mechanism
10. (Bonus) Implement fault tolerance with replication

## Troubleshooting

### "Connection refused" when starting client
- Ensure Name Server is running first
- Check IP and port are correct
- Verify firewall is not blocking connections

### "Failed to register with Name Server"
- Check NM logs in `name_server/nm_logs.txt`
- Ensure SS has connected successfully first

### "File not found" errors
- Use `VIEW` to list available files
- Check file permissions with `INFO <filename>`

### Compile errors
- Ensure `pthread` library is available
- Check gcc version (tested with gcc 7.5+)
- Run `make clean` and recompile

## Authors

- **Tejasvini** (Primary developer for this implementation)
- **Salvik** (Assigned: Core networking and basic commands)

## License

Educational project for Operating Systems course.
