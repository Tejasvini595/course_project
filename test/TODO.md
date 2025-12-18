# Implementation TODO List

## Priority 1: Core Functionality (Essential for basic working system)

### Name Server
- [ ] Complete file registration when SS connects
- [ ] Implement file-to-SS mapping with efficient lookup (Trie/HashMap)
- [ ] Add LRU cache for recent file lookups
- [ ] Handle SS heartbeat and failure detection
- [ ] Implement proper ACL (Access Control List) management
- [ ] Add metadata persistence (save/load on restart)
- [ ] Complete WRITE operation routing (get SS info, return to client)
- [ ] Implement EXEC operation (fetch file from SS, execute, return output)

### Storage Server
- [ ] Implement complete file metadata storage
- [ ] Add sentence parsing logic (split by `.`, `!`, `?`)
- [ ] Implement WRITE operation:
  - [ ] Parse sentence index
  - [ ] Lock sentence
  - [ ] Apply word-level updates
  - [ ] Handle sentence splitting on delimiter insertion
  - [ ] Unlock on ETIRW
- [ ] Add UNDO functionality (keep one backup per file)
- [ ] Implement STREAM (word-by-word with 0.1s delay)
- [ ] Handle DELETE with metadata cleanup
- [ ] Add data persistence (files + metadata)

### Client
- [ ] Complete WRITE command implementation:
  - [ ] Interactive mode for word updates
  - [ ] Handle ETIRW termination
  - [ ] Error handling for locked sentences
- [ ] Implement STREAM with proper display
- [ ] Add ADDACCESS/REMACCESS commands
- [ ] Implement EXEC command
- [ ] Add UNDO command
- [ ] Improve error message display
- [ ] Add command history (optional but nice)

## Priority 2: System Requirements

### Data Persistence
- [ ] File content persistence (already handled by filesystem)
- [ ] Metadata persistence (JSON/binary format)
- [ ] ACL persistence
- [ ] Handle SS restart and re-registration

### Logging
- [ ] Timestamp all log entries
- [ ] Include IP and port in logs
- [ ] Add operation duration tracking
- [ ] Implement log rotation (optional)

### Error Handling
- [ ] Comprehensive error codes (already defined)
- [ ] Proper error propagation through message protocol
- [ ] User-friendly error messages
- [ ] Network error recovery

### Efficient Search
- [ ] Implement Trie for filename lookup
- [ ] OR: Implement HashMap for O(1) lookup
- [ ] Add LRU cache for recent searches
- [ ] Benchmark and document performance

## Priority 3: Advanced Features

### Sentence-Level Locking
- [ ] Lock table in Storage Server
- [ ] Lock timeout mechanism
- [ ] Deadlock prevention
- [ ] Lock status in file INFO

### Direct Client-SS Communication
- [ ] NM returns SS address for READ/WRITE/STREAM
- [ ] Client establishes direct connection
- [ ] Handle SS failure mid-operation
- [ ] Proper connection cleanup

### Multi-threading
- [ ] Thread pool for client connections (optional optimization)
- [ ] Proper mutex usage around shared data structures
- [ ] Avoid race conditions in file updates
- [ ] Test with multiple concurrent clients

## Priority 4: Bonus Features (50 marks)

### Hierarchical Folders (10 marks)
- [ ] CREATEFOLDER implementation
- [ ] MOVE command
- [ ] VIEWFOLDER command
- [ ] Update VIEW to show folder structure
- [ ] Path-based file naming (folder/subfolder/file.txt)

### Checkpoints (15 marks)
- [ ] CHECKPOINT command (save state with tag)
- [ ] VIEWCHECKPOINT command
- [ ] REVERT to checkpoint
- [ ] LISTCHECKPOINTS command
- [ ] Storage format for checkpoints

### Request Access (5 marks)
- [ ] REQUESTACCESS command
- [ ] Store pending requests in NM
- [ ] Owner command to view requests
- [ ] APPROVEACCESS / DENYACCESS commands

### Fault Tolerance (15 marks)
- [ ] File replication across SS
- [ ] Async replication on WRITE
- [ ] NM detects SS failure (heartbeat)
- [ ] Failover to replica SS
- [ ] SS recovery and sync

### Unique Factor (5 marks)
- [ ] Ideas:
  - File versioning with Git-like diff
  - Real-time collaborative editing indicators
  - File compression for large files
  - Search within file contents
  - User activity dashboard
  - File sharing via links
  - Conflict resolution for concurrent writes
  - Rich text formatting support

## Testing Checklist

### Unit Tests
- [ ] Message serialization/deserialization
- [ ] Sentence parsing edge cases
- [ ] Word index calculation
- [ ] ACL permission checks
- [ ] Lock acquisition and release

### Integration Tests
- [ ] Single client CRUD operations
- [ ] Multiple clients reading same file
- [ ] Concurrent writes to different sentences
- [ ] Concurrent write attempts to same sentence
- [ ] SS registration and file discovery
- [ ] Client disconnection and reconnection

### Stress Tests
- [ ] 10+ concurrent clients
- [ ] Large files (1000+ sentences)
- [ ] Rapid WRITE operations
- [ ] SS failure during operation
- [ ] Network latency simulation

### Edge Cases
- [ ] Empty files
- [ ] Files with no sentence delimiters
- [ ] Word index out of range
- [ ] Sentence index out of range
- [ ] Username with special characters
- [ ] Filename conflicts
- [ ] Access after owner deletion
- [ ] UNDO on newly created file

## Code Quality

- [ ] Add comments to complex functions
- [ ] Consistent naming conventions
- [ ] Remove debug print statements
- [ ] Memory leak testing (valgrind)
- [ ] Code review by team members
- [ ] Update README with final architecture

## Documentation

- [ ] Architecture diagram
- [ ] Message protocol specification
- [ ] API documentation for each component
- [ ] User manual with examples
- [ ] Design decisions document
- [ ] Performance benchmarks

## Submission Prep

- [ ] Test on clean environment
- [ ] Ensure Makefile works
- [ ] Update README with build/run instructions
- [ ] Add demo video or screenshots (optional)
- [ ] Cite any external resources used
- [ ] Final code review
- [ ] GitHub repo is clean and organized

---

## Time Estimation (Total: ~80-100 hours for team of 3)

- Core functionality: 40-50 hours
- System requirements: 15-20 hours
- Testing and debugging: 15-20 hours
- Bonus features: 10-15 hours (optional)
- Documentation: 5-8 hours

## Weekly Milestones

### Week 1: Foundation
- Complete basic communication
- Implement VIEW, LIST, INFO
- File creation and deletion

### Week 2: Core Features
- Implement READ operation
- Implement WRITE with locking
- Add access control

### Week 3: Advanced Features
- STREAM and EXEC
- UNDO functionality
- Efficient search implementation

### Week 4: Polish & Bonus
- Bug fixes and testing
- Performance optimization
- Bonus features
- Documentation

---

**Remember**: Start with the simplest working version, then iterate!
