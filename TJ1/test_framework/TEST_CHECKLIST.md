# Docs++ Test Coverage Checklist

## Quick Reference: What Gets Tested

### ✅ Automated Tests (18 tests)

#### 1. Basic File Operations (40 marks)

| Feature | Test | Status | Marks | What It Tests |
|---------|------|--------|-------|---------------|
| CREATE | TestCreateFile | ✓ Auto | ~10 | File creation, NM-SS communication |
| VIEW | TestViewFiles | ✓ Auto | ~10 | List accessible files |
| VIEW -a -l -al | TestViewFilesWithFlags | ✓ Auto | ~10 | Flag parsing, detailed info |
| READ | TestReadFile | ✓ Auto | ~10 | Client-SS direct connection, content retrieval |
| DELETE | TestDeleteFile | ✓ Auto | ~10 | File deletion, ACL cleanup |

#### 2. Write Operations (30 marks)

| Feature | Test | Status | Marks | What It Tests |
|---------|------|--------|-------|---------------|
| WRITE basic | TestWriteFile | ✓ Auto | ~10 | Word insertion, ETIRW terminator |
| WRITE multiple | TestMultipleWrites | ✓ Auto | ~10 | Multiple updates in one session |
| WRITE delimiters | TestWriteWithSentenceDelimiters | ✓ Auto | ~10 | Sentence splitting (. ! ?) |

#### 3. Advanced Operations (90 marks)

| Feature | Test | Status | Marks | What It Tests |
|---------|------|--------|-------|---------------|
| UNDO | TestUndo | ✓ Auto | ~15 | Backup/restore mechanism |
| INFO | TestInfo | ✓ Auto | ~10 | Metadata retrieval |
| STREAM | TestStream | ✓ Auto | ~15 | Word-by-word with delays |
| LIST | TestListUsers | ✓ Auto | ~10 | User registry |
| ADDACCESS/REMACCESS | TestAccessControl | ✓ Auto | ~15 | ACL management |
| EXEC | TestExecute | ✓ Auto | ~15 | Shell command execution |

#### 4. Concurrency (Implicit marks)

| Feature | Test | Status | What It Tests |
|---------|------|--------|---------------|
| Sentence locking | TestConcurrentWrites | ✓ Auto | Basic write locking |
| Multiple clients | ⚠ Manual | Real concurrent access |

#### 5. System Requirements (40 marks)

| Feature | Test | Status | Marks | What It Tests |
|---------|------|--------|-------|---------------|
| Error handling | TestErrorHandling | ✓ Auto | ~5 | Error codes, messages |
| Logging | TestLogging | ✓ Auto | ~5 | Log files, entries |
| Data persistence | TestDataPersistence | ○ Manual | ~10 | Survives restart |
| Access control | TestAccessControl | ✓ Auto | ~5 | Permission checks |
| Efficient search | ⚠ Manual | ~15 | O(log N) or better |

### ⚠️ Manual Verification Required

#### Data Persistence
**What:** Files survive SS restart
**How to test:**
```bash
# 1. Create file
./client_app 127.0.0.1 9090
> testuser
> CREATE persist_test.txt
> EXIT

# 2. Restart SS
pkill -f './ss'
./ss SS1 127.0.0.1 8081 9081 127.0.0.1 8080 ./storage_ss1 &

# 3. Verify file exists
./client_app 127.0.0.1 9090
> testuser
> VIEW
# Should show persist_test.txt
```

#### Efficient Search
**What:** File lookup faster than O(N)
**How to test:**
1. Check code uses HashMap/Trie in `name_server.c`
2. Look for `find_file()` implementation
3. Verify not using linear search through array

**Expected:**
```c
// Good: Hash map or tree
typedef struct {
    char key[MAX_FILENAME];
    FileLocation* value;
    UT_hash_handle hh;  // uthash
} FileHashEntry;

// Bad: Linear search
for (int i = 0; i < file_count; i++) {
    if (strcmp(files[i].name, target) == 0) { ... }
}
```

#### Real Concurrent Access
**What:** Multiple clients can edit different sentences simultaneously
**How to test:**
```bash
# Terminal 1
./client_app 127.0.0.1 9090
> user1
> WRITE concurrent.txt 0
> 1 Sentence one.
# DON'T send ETIRW yet

# Terminal 2 (while Terminal 1 still in WRITE)
./client_app 127.0.0.1 9090
> user2
> WRITE concurrent.txt 1
> 1 Sentence two.
> ETIRW
# Should succeed (different sentence)

# Try same sentence
> WRITE concurrent.txt 0
# Should fail or wait (locked by user1)
```

### 🔍 What Each Test Validates

#### TestCreateFile
- ✓ Client can send CREATE command
- ✓ NM receives and routes to SS
- ✓ SS creates empty file
- ✓ File appears in VIEW
- ✓ Success message returned

**Potential Failures:**
- "File creation failed" → Check NM-SS communication
- "File exists" → Check if file already created (acceptable)

#### TestViewFiles
- ✓ Lists files user has access to
- ✓ Proper formatting (→ filename)
- ✓ Empty list if no files

**Potential Failures:**
- "VIEW command did not return file list" → Check VIEW implementation in client.c
- Empty output → Check NM maintains file list

#### TestViewFilesWithFlags
- ✓ VIEW -a shows all files (regardless of access)
- ✓ VIEW -l shows details (words, chars, owner, timestamp)
- ✓ VIEW -al combines both
- ✓ Proper table formatting

**Potential Failures:**
- "VIEW with flags not working" → Implement flag parsing
- Missing details → Add word/char count, timestamps to response

#### TestReadFile
- ✓ Client requests SS address from NM
- ✓ NM returns SS IP:port
- ✓ Client connects directly to SS
- ✓ SS sends file content
- ✓ Empty file returns empty content (OK)

**Potential Failures:**
- "READ command failed" → Check direct SS connection
- "File not found" → Verify file exists and has read access

#### TestWriteFile
- ✓ WRITE locks sentence
- ✓ Word insertion at correct index
- ✓ ETIRW releases lock
- ✓ Changes persisted to disk
- ✓ Changes readable via READ

**Potential Failures:**
- "Write succeeded but content not readable" → Check file persistence
- "Write command failed" → Check sentence/word index handling

#### TestMultipleWrites
- ✓ Multiple word updates in one WRITE session
- ✓ Updates applied in order
- ✓ Indices adjust after each insert
- ✓ All updates visible after ETIRW

**Potential Failures:**
- "Multiple writes not applied correctly" → Check index update logic
- Wrong order → Ensure sequential processing

#### TestWriteWithSentenceDelimiters
- ✓ Period (.) creates new sentence
- ✓ Exclamation (!) creates new sentence
- ✓ Question (?) creates new sentence
- ✓ Delimiters in middle of word handled (e.g., "e.g.")

**Potential Failures:**
- "Sentence delimiters not handled correctly" → Parse each delimiter as boundary
- Lost delimiters → Store delimiter with sentence

#### TestUndo
- ✓ Backup created before write
- ✓ UNDO restores previous version
- ✓ Only one level of undo
- ✓ Works for any user (not user-specific)

**Potential Failures:**
- "UNDO command failed" → Implement backup mechanism
- "Content not restored" → Check restore from backup logic

#### TestInfo
- ✓ Shows file owner
- ✓ Shows size in bytes
- ✓ Shows created/modified/accessed timestamps
- ✓ Shows access permissions
- ✓ Proper formatting

**Potential Failures:**
- "Missing information: X" → Add missing metadata to response
- Wrong values → Check timestamp tracking

#### TestStream
- ✓ Direct SS-to-client connection
- ✓ Words sent one at a time
- ✓ 0.1 second delay between words
- ✓ All words received in order

**Potential Failures:**
- "STREAM not implementing delays" → Add sleep(0.1) between words
- "STREAM command failed" → Check direct SS connection

#### TestListUsers
- ✓ NM tracks registered clients
- ✓ Returns list of usernames
- ✓ Current user included

**Potential Failures:**
- "LIST command not showing users" → Store client usernames in NM
- Empty list → Track clients on registration

#### TestAccessControl
- ✓ ADDACCESS -R grants read
- ✓ ADDACCESS -W grants read+write
- ✓ REMACCESS revokes access
- ✓ Owner always has full access
- ✓ Changes visible in INFO

**Potential Failures:**
- "ADDACCESS command not working" → Implement ACL in NM
- "Access not shown in INFO" → Include ACL in INFO response

#### TestExecute
- ✓ Get file content from SS
- ✓ Execute each line as shell command
- ✓ Execution happens on NM
- ✓ Output piped to client
- ✓ Multi-line commands supported

**Potential Failures:**
- "EXEC command not working" → Implement command execution
- No output → Check output piping to client

#### TestConcurrentWrites
- ✓ Different sentences can be edited concurrently
- ✓ Same sentence blocks (sentence lock)
- ✓ Lock released after ETIRW

**Note:** Simplified test. Full concurrency needs multiple client processes.

**Potential Failures:**
- "Basic write failed" → Fix write implementation first
- Need manual test → Run multiple clients simultaneously

#### TestErrorHandling
- ✓ File not found returns error
- ✓ Invalid sentence index returns error
- ✓ Invalid word index returns error
- ✓ Permission denied returns error
- ✓ Sentence locked returns error
- ✓ Clear error messages

**Potential Failures:**
- "Insufficient error handling" → Add error codes for all failure cases
- Unclear errors → Improve error messages

#### TestDataPersistence
- Skipped (requires server restart)
- Manual verification needed

**How to verify:**
1. Create file with content
2. Stop SS: `pkill -f './ss'`
3. Restart SS: `./ss ...`
4. Check file still exists and has content

#### TestLogging
- ✓ nm_logs.txt exists and has entries
- ✓ ss_logs.txt exists and has entries
- ✓ Logs include timestamps
- ✓ Logs include operation details

**Potential Failures:**
- "Logging not implemented" → Create log files
- Empty logs → Call fprintf() and fflush() for each operation

## Test Result Interpretation

### 100% Pass Rate (18/18)
**Estimated Score:** ~190-200/200 marks
- All core functionality working
- Good error handling
- Proper logging
- Manual checks still needed: persistence, efficient search

### 80-95% Pass Rate (14-17/18)
**Estimated Score:** ~160-180/200 marks
- Most features working
- Some advanced features missing
- May have some error handling gaps
- Focus on failed tests for improvement

### 60-80% Pass Rate (11-14/18)
**Estimated Score:** ~120-160/200 marks
- Basic operations working
- Advanced features need work
- Error handling incomplete
- Review write operations and access control

### Below 60% (< 11/18)
**Estimated Score:** < 120/200 marks
- Core functionality issues
- Need to fix basic operations first
- Review client-NM-SS communication flow
- Check server logs for errors

## Common Failure Patterns

### All Tests Fail
**Likely Cause:** Servers not starting
**Fix:**
1. Check compilation: `make clean && make`
2. Check ports available: `lsof -i :8080`
3. Check executables exist: `ls -la nm ss client_app`

### Basic Operations Pass, Advanced Fail
**Likely Cause:** Missing advanced features
**Fix:**
1. Implement features one by one
2. Start with INFO (easier)
3. Then UNDO (needs backup)
4. Then STREAM, EXEC, ACCESS

### Write Tests Fail
**Likely Cause:** Sentence parsing or persistence issues
**Fix:**
1. Check sentence structure in `storage_server.c`
2. Verify word index logic
3. Ensure writes persist to disk immediately
4. Test delimiter handling

### Intermittent Failures
**Likely Cause:** Race conditions or timing issues
**Fix:**
1. Add proper locking (pthread_mutex)
2. Check for thread safety
3. Increase timeouts in test config
4. Review concurrent access handling

## Next Steps After Running Tests

1. **Run the tests:**
   ```bash
   python3 test_framework/test_runner.py
   ```

2. **Review failures:**
   - Check console output for suggestions
   - Read detailed log in `test_results/`

3. **Fix issues one by one:**
   - Start with highest-impact failures
   - Basic operations before advanced
   - Test after each fix

4. **Re-run tests:**
   ```bash
   ./test_framework/quick_test.sh
   ```

5. **Manual verification:**
   - Test persistence (restart SS)
   - Check efficient search (code review)
   - Test real concurrency (multiple clients)

6. **Review logs:**
   ```bash
   tail -f name_server/nm_logs.txt
   tail -f storage_ss1/ss_logs.txt
   ```

## Bonus Features (Not Tested)

These aren't covered by automated tests but can earn extra marks:

- **Hierarchical Folders** (+10): CREATEFOLDER, MOVE, VIEWFOLDER
- **Checkpoints** (+15): CHECKPOINT, VIEWCHECKPOINT, REVERT, LISTCHECKPOINTS
- **Request Access** (+5): User requests, owner approves/denies
- **Fault Tolerance** (+15): Replication, failure detection, recovery
- **Unique Factor** (+5): Your creative addition

## Summary

**Total Automated Tests:** 18
**Coverage:** ~160/200 marks (80%)
**Manual Required:** ~40/200 marks (20%)

The framework tests all implementable features automatically and provides clear guidance on fixing failures. Use it iteratively during development for best results!
