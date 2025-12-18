# Bonus Feature Test Documentation

This document describes all 21 test cases for the bonus features (50 marks total).

## Test Categories

### 1. Hierarchical Folder Structure (10 marks) - 4 tests

#### TestCreateFolder
**What it tests:** Creating a new folder using `CREATEFOLDER <foldername>`
- Creates a folder named "documents"
- Expects success message containing "success" or "created"
- **Implementation hint:** NM should track folder hierarchy, SS should support folder creation

#### TestMoveFileToFolder
**What it tests:** Moving files into folders using `MOVE <filename> <foldername>`
- Creates folder "projects" and file "myfile.txt"
- Moves file into folder
- Expects success message with "moved"
- **Implementation hint:** Update file path in NM metadata, physically move on SS

#### TestViewFolder
**What it tests:** Listing folder contents with `VIEWFOLDER <foldername>`
- Creates folder "data", file "datafile.txt", moves file to folder
- Views folder contents
- Expects to see "datafile.txt" in output
- **Implementation hint:** Query NM for files with matching parent path

#### TestNestedFolders
**What it tests:** Creating subfolders within folders
- Creates "parent" folder then "parent/child" subfolder
- Tests path parsing with '/' separator
- **Implementation hint:** Split paths, create intermediate folders if needed

---

### 2. Checkpoints (15 marks) - 4 tests

#### TestCreateCheckpoint
**What it tests:** Saving file state with tag using `CHECKPOINT <filename> <tag>`
- Creates file, writes content, creates checkpoint named "v1"
- Expects success confirmation
- **Implementation hint:** Store file snapshot with tag in SS or NM metadata

#### TestViewCheckpoint
**What it tests:** Viewing checkpoint content with `VIEWCHECKPOINT <filename> <tag>`
- Creates checkpoint "original" with content "Original version"
- Views checkpoint and verifies content displayed
- **Implementation hint:** Retrieve stored checkpoint from SS, display to client

#### TestRevertCheckpoint
**What it tests:** Restoring file to checkpoint using `REVERT <filename> <tag>`
- Creates checkpoint "v1" with "Version one"
- Modifies file to "Version two modified"
- Reverts to v1, reads file to verify "Version one" restored
- **Implementation hint:** Replace current file with checkpoint snapshot on SS

#### TestListCheckpoints
**What it tests:** Listing all checkpoints with `LISTCHECKPOINTS <filename>`
- Creates 3 checkpoints: alpha, beta, gamma
- Lists all checkpoints
- Expects all 3 tags in output
- **Implementation hint:** Query NM/SS for checkpoint metadata, display with timestamps

---

### 3. Request Access (5 marks) - 4 tests

#### TestRequestAccess
**What it tests:** Non-owner requests file access using `REQUESTACCESS -R/-W <filename>`
- User "owner_user" creates file
- User "requester_user" requests read access
- Expects request accepted confirmation
- **Implementation hint:** Store request in NM queue with (requester, file, permission)

#### TestApproveAccess
**What it tests:** Owner approves request with `APPROVEACCESS <filename> <username>`
- Owner creates file, requester requests access
- Owner approves request
- Verifies requester can now read file
- **Implementation hint:** Add requester to ACL, remove from pending queue

#### TestDenyAccess
**What it tests:** Owner denies request with `DENYACCESS <filename> <username>`
- Owner creates file, requester requests write access
- Owner denies request
- Expects denial confirmation
- **Implementation hint:** Remove from pending queue without modifying ACL

#### TestListAccessRequests
**What it tests:** Owner views pending requests with `LISTREQUESTS`
- Owner creates file, 3 users request access
- Owner lists all pending requests
- Expects to see requester usernames
- **Implementation hint:** Query NM for requests where current user is file owner

---

### 4. Efficient Search (15 marks) - 4 tests

#### TestEfficientFileSearch
**What it tests:** O(1) or O(log n) file lookup performance
- Creates 20 files
- Measures time to locate specific file (searchfile15.txt)
- Expects lookup < 0.5 seconds
- **Implementation hint:** Use hash table for O(1) or balanced tree for O(log n)
- **What to avoid:** Linear scanning through file list (O(n))

#### TestPrefixSearch
**What it tests:** Prefix-based search with `SEARCH PREFIX <prefix>`
- Creates files: project_report, project_data, project_notes
- Searches for prefix "project"
- Expects all 3 files in results
- **Implementation hint:** Implement Trie data structure for O(k) prefix matching where k = prefix length

#### TestSearchCache
**What it tests:** Caching speeds up repeated searches
- Accesses same file twice
- Measures both access times
- Expects 2nd access faster or equal (cache hit)
- **Implementation hint:** LRU cache storing (filename → SS address) mapping

#### TestSearchStats
**What it tests:** Search efficiency metrics with `SEARCHSTATS`
- Performs searches (including cache hits)
- Requests statistics
- Expects output showing cache hits/misses
- **Implementation hint:** Track cache hit rate, search count, average lookup time

---

### 5. Fault Tolerance (15 marks) - 3 tests

#### TestFileReplication
**What it tests:** Automatic file replication across multiple SS
- Creates file and writes content
- Waits 1 second for async replication
- Reads file back (potentially from replica)
- **Implementation hint:** On CREATE/WRITE, async copy to secondary SS

#### TestStorageServerFailureDetection
**What it tests:** NM detects when SS becomes unresponsive
- Creates multiple files
- Verifies system remains operational
- **Implementation hint:** Implement PING/heartbeat mechanism, mark SS inactive after timeout

#### TestStorageServerRecovery
**What it tests:** SS rejoins system after restart
- Verifies system handles SS reconnection
- **Implementation hint:** Allow SS re-registration, sync data from replicas, mark as active

---

## Running Bonus Tests

### Run all tests including bonus features:
```bash
cd test_framework
python3 test_runner.py
```

### Run only bonus feature tests:
```bash
python3 test_runner.py --category "Hierarchical Folders"
python3 test_runner.py --category "Checkpoints"
python3 test_runner.py --category "Access Requests"
python3 test_runner.py --category "Efficient Search"
python3 test_runner.py --category "Fault Tolerance"
```

### Run with verbose output for debugging:
```bash
python3 test_runner.py --verbose --category "Checkpoints"
```

---

## Implementation Checklist

### Hierarchical Folders
- [ ] Parse folder paths with '/' separator
- [ ] Track folder-file parent-child relationships in NM
- [ ] Support CREATEFOLDER, MOVE, VIEWFOLDER commands
- [ ] Create physical folders on SS storage

### Checkpoints
- [ ] Store file snapshots with user-defined tags
- [ ] Support CHECKPOINT, VIEWCHECKPOINT, REVERT, LISTCHECKPOINTS
- [ ] Store checkpoints in SS .metadata or separate checkpoint directory
- [ ] Track checkpoint metadata (tag, timestamp, size)

### Request Access
- [ ] Implement pending request queue in NM
- [ ] Support REQUESTACCESS, APPROVEACCESS, DENYACCESS, LISTREQUESTS
- [ ] Link requests to file owners for approval workflow
- [ ] Update ACL only on approval

### Efficient Search
- [ ] Implement hash table for O(1) exact filename lookup
- [ ] Implement Trie for O(k) prefix search
- [ ] Add LRU cache for recent file locations
- [ ] Track cache hits/misses for SEARCHSTATS

### Fault Tolerance
- [ ] Async replication: duplicate files to secondary SS
- [ ] Heartbeat/PING: detect SS failures
- [ ] Failover: redirect to replica on primary failure
- [ ] Recovery: re-sync data when SS rejoins

---

## Expected Test Results

### If All Features Implemented:
```
Hierarchical Folders     4/4  (100.0%)
Checkpoints              4/4  (100.0%)
Access Requests          4/4  (100.0%)
Efficient Search         4/4  (100.0%)
Fault Tolerance          3/3  (100.0%)

Total Bonus: 19/19 tests passed
```

### Partial Implementation:
- Each category can be implemented independently
- Tests provide specific suggestions for missing features
- Focus on categories with highest marks first (Checkpoints, Efficient Search, Fault Tolerance)

---

## Tips for Implementation

1. **Start with data structures:** Hash table and Trie for search efficiency
2. **Add commands incrementally:** Client → Protocol → NM → SS
3. **Test as you go:** Run individual category tests frequently
4. **Use existing patterns:** UNDO mechanism similar to checkpoints, ACCESS similar to requests
5. **Leverage metadata:** Store all extra info in .metadata files on SS

---

## Troubleshooting

### Tests timing out
- Increase `COMMAND_TIMEOUT` in `test_config.py`
- Check server logs for blocking operations

### Tests failing with "command not working"
- Command not implemented in client CLI parser
- Message type not defined in protocol.h
- Handler not implemented in NM/SS

### Replication/fault tolerance tests inconclusive
- These are hard to test without actually killing processes
- Focus on infrastructure: async threads, heartbeat mechanism
- Manual testing recommended for full verification

---

## Scoring Guide

Each test is worth different amounts based on feature complexity:
- Hierarchical Folders: ~2.5 marks per test
- Checkpoints: ~3.75 marks per test
- Access Requests: ~1.25 marks per test  
- Efficient Search: ~3.75 marks per test
- Fault Tolerance: ~5 marks per test

**Total: 50 marks** across all bonus features
