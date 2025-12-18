# Distributed File System - Course Project

A simplified distributed document system similar to Google Docs, implementing concurrency control and access management.

## Project Structure

```
.
├── src/
│   ├── name_server/       # Name Server (central coordinator)
│   ├── storage_server/    # Storage Server (file storage)
│   ├── client/            # Client (user interface)
│   └── common/            # Shared utilities
├── include/               # Header files
├── logs/                  # Log files
├── data/                  # Storage server data
├── build/                 # Compiled objects
├── bin/                   # Executables
└── Makefile              # Build system

```

## System Architecture

### Components

1. **Name Server (NM)**
   - Central coordinator
   - Manages file-to-storage-server mappings
   - Handles access control
   - Routes client requests
   - Port: 8080 (default)

2. **Storage Server (SS)**
   - Stores actual file data
   - Handles concurrent reads/writes
   - Implements sentence-level locking
   - Manages file operations
   - Port: 9000+ (default)

3. **Client**
   - User interface
   - Communicates with NM
   - Direct connection to SS for data operations

## Building the Project

```bash
# Build all components
make

# Build individual components
make dirs
make bin/name_server
make bin/storage_server
make bin/client

# Clean build artifacts
make clean
```

## Running the System

### 1. Start Name Server
```bash
./bin/name_server [port]
# Example:
./bin/name_server 8080
```

### 2. Start Storage Server(s)
```bash
./bin/storage_server <nm_ip> <nm_port> <storage_path>
# Example:
./bin/storage_server 127.0.0.1 8080 ./data/ss1
```

You can start multiple storage servers with different storage paths:
```bash
./bin/storage_server 127.0.0.1 8080 ./data/ss2
```

### 3. Start Client(s)
```bash
./bin/client <nm_ip> <nm_port>
# Example:
./bin/client 127.0.0.1 8080
```

## Available Commands

### File Operations
- `VIEW` - List accessible files
- `VIEW -a` - List all files in system
- `VIEW -l` - List files with details (word count, owner, etc.)
- `VIEW -al` - Combine flags
- `READ <filename>` - Display file content
- `CREATE <filename>` - Create new file
- `DELETE <filename>` - Delete file (owner only)
- `INFO <filename>` - Show file metadata

### Write Operations
```
WRITE <filename> <sentence_index>
<word_index> <content>
<word_index> <content>
...
ETIRW
```

Example:
```
WRITE test.txt 0
1 Hello world
ETIRW
```

### Access Control
- `ADDACCESS -R <filename> <username>` - Grant read access
- `ADDACCESS -W <filename> <username>` - Grant write access
- `REMACCESS <filename> <username>` - Remove access

### Other Operations
- `LIST` - Show all users
- `STREAM <filename>` - Stream file word-by-word
- `EXEC <filename>` - Execute file as shell commands
- `UNDO <filename>` - Revert last change
- `HELP` - Show commands
- `EXIT` - Disconnect

## Implementation Status

### ✅ Completed (Basic Framework)
- [x] Project structure
- [x] Common utilities and message protocol
- [x] Basic Name Server skeleton
- [x] Basic Storage Server skeleton
- [x] Basic Client skeleton
- [x] Logging framework
- [x] Error handling framework
- [x] Socket communication

### 🚧 To Implement (Core Features - 150 marks)
- [ ] VIEW command with flags (10 marks)
- [ ] READ operation (10 marks)
- [ ] CREATE operation (10 marks)
- [ ] WRITE operation with sentence locking (30 marks)
- [ ] UNDO functionality (15 marks)
- [ ] INFO command (10 marks)
- [ ] DELETE operation (10 marks)
- [ ] STREAM with 0.1s delay (15 marks)
- [ ] LIST users (10 marks)
- [ ] Access control (ADDACCESS/REMACCESS) (15 marks)
- [ ] EXEC command (15 marks)

### 🚧 To Implement (System Requirements - 40 marks)
- [ ] Data persistence (10 marks)
- [ ] Access control enforcement (5 marks)
- [ ] Comprehensive logging (5 marks)
- [ ] Error handling (5 marks)
- [ ] Efficient search (Tries/HashMap) (15 marks)

### 🚧 To Implement (Specifications - 10 marks)
- [ ] Complete initialization protocol
- [ ] Name Server storage & routing
- [ ] Storage Server dynamic registration
- [ ] Client-SS direct communication

### 🎁 Bonus Features (50 marks - Optional)
- [ ] Hierarchical folder structure (10 marks)
- [ ] Checkpoints (15 marks)
- [ ] Request access feature (5 marks)
- [ ] Fault tolerance & replication (15 marks)
- [ ] Unique factor (5 marks)

## Key Implementation Notes

### Sentence Parsing
- Sentences end with `.`, `!`, or `?`
- Every occurrence is a delimiter (e.g., "e.g." creates multiple sentences)
- Words separated by spaces

### Concurrency
- Multiple clients can read simultaneously
- Only one user can edit a sentence at a time
- Sentence-level locking during WRITE operations
- Use mutexes/semaphores for synchronization

### Write Operation Flow
1. Client sends WRITE request to NM
2. NM checks access and returns SS info
3. Client connects directly to SS
4. SS locks the sentence
5. Client sends word updates
6. Client sends ETIRW to unlock
7. SS updates file and saves backup for UNDO

### Data Structures to Implement
- **Trie/HashMap** for efficient file lookup (O(log n) or better)
- **LRU Cache** for recent searches
- **Access Control List (ACL)** per file
- **Sentence locks** with username tracking

## Testing Strategy

1. **Single Client, Single SS**
   - Test basic operations
   - Verify file creation/deletion
   - Check access control

2. **Multiple Clients, Single SS**
   - Test concurrent reads
   - Test sentence locking
   - Verify access permissions

3. **Multiple Clients, Multiple SS**
   - Test load distribution
   - Test SS registration
   - Verify file routing

4. **Edge Cases**
   - Invalid filenames
   - Out-of-range indices
   - Locked sentence access
   - SS disconnection during operation

## Debugging Tips

1. **Use Wireshark** to inspect TCP packets
2. **Check log files** in `logs/` directory
3. **Use netcat** for testing individual components:
   ```bash
   nc -l 8080  # Mock name server
   ```
4. **Enable verbose logging** in code
5. **Test with small files** first

## Development Workflow

1. **Phase 1**: Complete basic operations (VIEW, READ, CREATE, INFO, LIST)
2. **Phase 2**: Implement WRITE with sentence locking
3. **Phase 3**: Add access control and UNDO
4. **Phase 4**: Implement STREAM and EXEC
5. **Phase 5**: Optimize with efficient data structures
6. **Phase 6**: Add bonus features

## Team Collaboration

- **Modular design**: Each team member can work on different components
- **Use branches**: Feature branches for each functionality
- **Regular integration**: Merge and test frequently
- **Document assumptions**: Keep track of design decisions

## Important Deadlines

- **Deadline**: 18 November 2025, 11:59 PM IST
- **No extensions**: Plan accordingly

## Resources

- [TCP Socket Programming](https://beej.us/guide/bgnet/)
- [POSIX Threads](https://man7.org/linux/man-pages/man7/pthreads.7.html)
- [File I/O Operations](https://www.gnu.org/software/libc/manual/html_node/I_002fO-Overview.html)
- Course lecture slides and tutorials

## Contact

- Check doubts document on course website
- GitHub Classroom for submission

---

**Good luck! Start early and have fun building the system!** 🚀
