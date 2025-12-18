# 📋 Complete Manual Testing Guide - All 68 Tests

This document provides **exact manual steps** to replicate all 68 automated tests. Each test shows the exact commands to run.

---

## 🚀 Setup Instructions

### Prerequisites
```bash
cd /home/Tj/Desktop/osn/course-project-quantumpackets/TJ
make clean && make
```

### Start Servers (Run in separate terminals)

#### Terminal 1: Name Server
```bash
cd /home/Tj/Desktop/osn/course-project-quantumpackets/TJ
./nm 8080 9090
```

#### Terminal 2: Storage Server 1
```bash
cd /home/Tj/Desktop/osn/course-project-quantumpackets/TJ
./ss SS1 127.0.0.1 8081 9081 127.0.0.1 8080 ./storage_ss1
```

#### Terminal 3: Storage Server 2
```bash
cd /home/Tj/Desktop/osn/course-project-quantumpackets/TJ
./ss SS2 127.0.0.1 8082 9082 127.0.0.1 8080 ./storage_ss2
```

#### Terminal 4: Storage Server 3 (Optional - for concurrency)
```bash
cd /home/Tj/Desktop/osn/course-project-quantumpackets/TJ
mkdir -p ./storage_ss3
./ss SS3 127.0.0.1 8083 9083 127.0.0.1 8080 ./storage_ss3
```

#### Terminal 5: Storage Server 4 (Optional - for concurrency)
```bash
cd /home/Tj/Desktop/osn/course-project-quantumpackets/TJ
mkdir -p ./storage_ss4
./ss SS4 127.0.0.1 8084 9084 127.0.0.1 8080 ./storage_ss4
```

Wait 3 seconds for servers to initialize.

### Start Client (Run in new terminal)
```bash
cd /home/Tj/Desktop/osn/course-project-quantumpackets/TJ
./client_app 127.0.0.1 9090
```

---

## 📝 Test Cases (68 Total)

### Category: Basic Operations (14 tests)

---

#### Test 1/68: Create File
**Category:** Basic Operations  
**Description:** Test creating a new file  

**Commands:**
```
CREATE test_file.txt
```

**Expected Output:** Success message or file created confirmation

**Pass Criteria:** 
- No error message
- File creation acknowledged
- 'success' or 'created' in output

---

#### Test 2/68: Read Empty File
**Category:** Basic Operations  
**Description:** Test reading a file with no content  

**Commands:**
```
CREATE empty_file.txt
READ empty_file.txt
```

**Expected Output:** Empty or "no content" message

**Pass Criteria:** 
- No error (file exists)
- Output indicates empty file or shows nothing

---

#### Test 3/68: Delete File
**Category:** Basic Operations  
**Description:** Test deleting an existing file  

**Commands:**
```
CREATE delete_test.txt
DELETE delete_test.txt
```

**Expected Output:** File deleted confirmation

**Pass Criteria:** 
- 'success' or 'deleted' in output
- No error message

---

#### Test 4/68: List Files
**Category:** Basic Operations  
**Description:** Test listing all files in system  

**Setup:**
```
CREATE file1.txt
CREATE file2.txt
CREATE file3.txt
```

**Commands:**
```
LIST
```

**Expected Output:** List containing file1.txt, file2.txt, file3.txt

**Pass Criteria:** 
- At least 2 of the 3 files shown
- OR 'list' or 'files' in output

---

#### Test 5/68: Get File Information
**Category:** Basic Operations  
**Description:** Test INFO command shows file metadata  

**Commands:**
```
CREATE info_test.txt
INFO info_test.txt
```

**Expected Output:** File metadata (size, location, owner, etc.)

**Pass Criteria:** 
- 'size' or 'owner' or 'storage' in output
- No error message

---

#### Test 6/68: Copy File
**Category:** Basic Operations  
**Description:** Test copying a file  

**Commands:**
```
CREATE original.txt
COPY original.txt copied.txt
LIST
```

**Expected Output:** Both files in list

**Pass Criteria:** 
- 'copied' or 'copy' in output
- OR LIST shows both files

---

#### Test 7/68: File Not Found
**Category:** Basic Operations  
**Description:** Test error handling for non-existent file  

**Commands:**
```
READ nonexistent_file_xyz.txt
```

**Expected Output:** Error message

**Pass Criteria:** 
- 'error' or 'not found' or 'does not exist' in output

---

#### Test 8/68: Duplicate File Creation
**Category:** Basic Operations  
**Description:** Test creating file that already exists  

**Commands:**
```
CREATE duplicate.txt
CREATE duplicate.txt
```

**Expected Output:** Error or warning about existing file

**Pass Criteria:** 
- 'exists' or 'already' in output
- OR no error (overwrites accepted)

---

#### Test 9/68: Stream File
**Category:** Basic Operations  
**Description:** Test streaming file content word by word  

**Setup:**
```
CREATE stream_test.txt
WRITE stream_test.txt 0
1 The quick brown fox jumps over the lazy dog.
ETIRW
```

**Commands:**
```
STREAM stream_test.txt
```

**Expected Output:** Words displayed one by one: The, quick, brown, fox...

**Pass Criteria:** 
- At least 5 words from the sentence appear
- Words displayed separately (streaming behavior)

---

#### Test 10/68: Create in Specific Storage Server
**Category:** Basic Operations  
**Description:** Test file creation on specific SS  

**Commands:**
```
CREATE specific_ss_file.txt
INFO specific_ss_file.txt
```

**Expected Output:** File info showing storage location (SS1 or SS2)

**Pass Criteria:** 
- 'SS' or 'storage' in output
- File successfully created

---

#### Test 11/68: Get Storage Server Info
**Category:** Basic Operations  
**Description:** Test retrieving SS information  

**Commands:**
```
CREATE ss_info_test.txt
INFO ss_info_test.txt
```

**Expected Output:** Storage server details (IP, port, SS name)

**Pass Criteria:** 
- Shows IP address (127.0.0.1) or SS identifier
- Port number visible

---

#### Test 12/68: Multiple Sequential Creates
**Category:** Basic Operations  
**Description:** Test creating multiple files in sequence  

**Commands:**
```
CREATE seq1.txt
CREATE seq2.txt
CREATE seq3.txt
CREATE seq4.txt
CREATE seq5.txt
LIST
```

**Expected Output:** All 5 files in list

**Pass Criteria:** 
- At least 4 of 5 files appear in LIST

---

#### Test 13/68: File Access Permissions
**Category:** Basic Operations  
**Description:** Test file ownership and permissions  

**Setup (as user1):**
```
CREATE owned_file.txt
```

**Commands (as different user in new client):**
```
./client_app 127.0.0.1 9090
# In new client (different user):
READ owned_file.txt
```

**Expected Output:** Permission denied error OR access granted

**Pass Criteria:** 
- System handles ownership correctly
- Clear response (allowed or denied)

---

#### Test 14/68: Case Sensitive Filenames
**Category:** Basic Operations  
**Description:** Test case sensitivity in file names  

**Commands:**
```
CREATE TestFile.txt
CREATE testfile.txt
LIST
```

**Expected Output:** Both files exist (case-sensitive) OR only one (case-insensitive)

**Pass Criteria:** 
- System consistently handles case
- No crash or undefined behavior

---

### Category: Write Operations (10 tests)

---

#### Test 15/68: Basic Write
**Category:** Write Operations  
**Description:** Test writing single sentence to file  

**Commands:**
```
CREATE write_test.txt
WRITE write_test.txt 0
1 Hello world.
ETIRW
READ write_test.txt
```

**Expected Output:** "Hello world." in READ output

**Pass Criteria:** 
- 'hello' in output (case-insensitive)
- Content readable

---

#### Test 16/68: Multi-line Write
**Category:** Write Operations  
**Description:** Test writing multiple sentences  

**Commands:**
```
CREATE multi_write.txt
WRITE multi_write.txt 0
1 First sentence.
2 Second sentence.
3 Third sentence.
ETIRW
READ multi_write.txt
```

**Expected Output:** All three sentences in READ

**Pass Criteria:** 
- At least 2 of 3 sentences appear
- 'first' and 'second' in output

---

#### Test 17/68: Write with Delimiters
**Category:** Write Operations  
**Description:** Test sentence delimiter handling (. ! ?)  

**Commands:**
```
CREATE delim_test.txt
WRITE delim_test.txt 0
1 This is sentence one. This is sentence two! Is this sentence three?
ETIRW
READ delim_test.txt
```

**Expected Output:** Multiple sentences parsed correctly

**Pass Criteria:** 
- All three sentence fragments present
- Delimiters properly handled

---

#### Test 18/68: Overwrite Existing Content
**Category:** Write Operations  
**Description:** Test overwriting file content  

**Setup:**
```
CREATE overwrite_test.txt
WRITE overwrite_test.txt 0
1 Original content.
ETIRW
```

**Commands:**
```
WRITE overwrite_test.txt 0
1 New content.
ETIRW
READ overwrite_test.txt
```

**Expected Output:** "New content." (original replaced)

**Pass Criteria:** 
- 'new content' in output
- 'original' NOT in output (or overwritten)

---

#### Test 19/68: Write to Specific Sentence Index
**Category:** Write Operations  
**Description:** Test writing to sentence index > 0  

**Setup:**
```
CREATE index_test.txt
WRITE index_test.txt 0
1 Sentence zero.
ETIRW
```

**Commands:**
```
WRITE index_test.txt 1
1 Sentence one.
ETIRW
READ index_test.txt
```

**Expected Output:** Both sentences present

**Pass Criteria:** 
- Both 'sentence zero' and 'sentence one' in output

---

#### Test 20/68: Delimiter in Middle of Word (e.g. e.g.)
**Category:** Advanced Write Operations  
**Description:** Test delimiter handling in words like 'e.g.' and 'Umm… ackchually!'  

**Commands:**
```
CREATE delim_word_test.txt
WRITE delim_word_test.txt 0
1 I love e.g. examples! Umm… ackchually! This is Dr. Smith's work?
ETIRW
READ delim_word_test.txt
```

**Expected Output:** Content with delimiters in words

**Pass Criteria:** 
- At least 3 key words present: love, examples, ackchually, work
- Content readable

---

#### Test 21/68: Write with Only Spaces
**Category:** Advanced Write Operations  
**Description:** Test handling words that are just spaces  

**Commands:**

```
CREATE space_only_test.txt
WRITE space_only_test.txt 0
1 Word1     Word2.
ETIRW
READ space_only_test.txt
```

**Expected Output:** Multiple spaces preserved or normalized

**Pass Criteria:** 
- Both Word1 and Word2 present
- Spaces handled gracefully

---

#### Test 22/68: Large Document Write (No Size Limit)
**Category:** Advanced Write Operations  
**Description:** Test writing large documents with many words  

**Commands:**
```
CREATE large_doc.txt
WRITE large_doc.txt 0
1 word0 word1 word2 word3 word4 word5 word6 word7 word8 word9 word10 word11 word12 word13 word14 word15 word16 word17 word18 word19 word20 word21 word22 word23 word24 word25 word26 word27 word28 word29 word30 word31 word32 word33 word34 word35 word36 word37 word38 word39 word40 word41 word42 word43 word44 word45 word46 word47 word48 word49.
ETIRW
READ large_doc.txt
```

**Expected Output:** At least 25+ words present

**Pass Criteria:** 
- At least 50% of words readable (≥25 words)
- File is readable without errors

---

#### Test 23/68: Write Multiple Different Sentences
**Category:** Advanced Write Operations  
**Description:** Test writing to different sentence indices  

**Commands:**
```
CREATE multi_sent.txt
WRITE multi_sent.txt 0
1 First sentence.
ETIRW
WRITE multi_sent.txt 1
1 Second sentence.
ETIRW
READ multi_sent.txt
```

**Expected Output:** Both sentences at different indices

**Pass Criteria:** 
- Both 'first' and 'second' in output

---

#### Test 24/68: Undo Last Write
**Category:** Write Operations  
**Description:** Test UNDO command  

**Setup:**
```
CREATE undo_test.txt
WRITE undo_test.txt 0
1 Original sentence.
ETIRW
```

**Commands:**
```
WRITE undo_test.txt 0
1 Modified sentence.
ETIRW
UNDO undo_test.txt
READ undo_test.txt
```

**Expected Output:** "Original sentence." (undo successful)

**Pass Criteria:** 
- 'original' in output
- 'modified' NOT in output

---

### Category: Advanced Operations (11 tests)

---

#### Test 25/68: Concurrent Read- tmrw
**Category:** Concurrent Operations  
**Description:** Test multiple users reading same file  

**Setup in Terminal A:**
```
CREATE concurrent_read.txt
WRITE concurrent_read.txt 0
1 Concurrent test content.
ETIRW
```

**Commands - Start 2 more clients in separate terminals:**

**Terminal B:**
```
./client_app 127.0.0.1 9090
READ concurrent_read.txt
```

**Terminal C:**
```
./client_app 127.0.0.1 9090
READ concurrent_read.txt
```

**Expected Output:** Both clients can read simultaneously

**Pass Criteria:** 
- Both clients get content without errors
- No "locked" or "busy" errors

---

#### Test 26/68: Concurrent Write (Lock Test)
**Category:** Concurrent Operations  
**Description:** Test sentence locking during writes  

**Setup in Terminal A:**
```
CREATE concurrent_test.txt
WRITE concurrent_test.txt 0
1 Initial content.
ETIRW
```

**Commands:**

**Terminal A (start write but don't finish):**
```
WRITE concurrent_test.txt 0
1 User A writing...
# DON'T type ETIRW yet
```

**Terminal B (try to write same sentence):**
```
./client_app 127.0.0.1 9090
WRITE concurrent_test.txt 0
1 User B writing...
```

**Expected Output:** Terminal B gets "locked" or "busy" error

**Pass Criteria:** 
- Second write blocked or queued
- 'locked' or 'in use' in Terminal B

---

#### Test 27/68: Multiple Undo Operations
**Category:** Advanced Operations  
**Description:** Test multiple consecutive UNDOs  

**Commands:**
```
CREATE multi_undo.txt
WRITE multi_undo.txt 0
1 Version 1.
ETIRW
WRITE multi_undo.txt 0
1 Version 2.
ETIRW
WRITE multi_undo.txt 0
1 Version 3.
ETIRW
UNDO multi_undo.txt
UNDO multi_undo.txt
READ multi_undo.txt
```

**Expected Output:** "Version 1." (both undos applied)

**Pass Criteria:** 
- 'version 1' in output
- OR shows Version 2 (at least 1 undo worked)

---

#### Test 28/68: Redo After Undo
**Category:** Advanced Operations  
**Description:** Test REDO command after UNDO  

**Setup:**
```
CREATE redo_test.txt
WRITE redo_test.txt 0
1 Original.
ETIRW
WRITE redo_test.txt 0
1 Modified.
ETIRW
UNDO redo_test.txt
```

**Commands:**
```
REDO redo_test.txt
READ redo_test.txt
```

**Expected Output:** "Modified." (redo successful)

**Pass Criteria:** 
- 'modified' in output
- REDO restored the undone change

---

#### Test 29/68: Cross-file Undo
**Category:** Advanced Operations  
**Description:** Test undo doesn't affect other files  

**Setup:**
```
CREATE file_a.txt
CREATE file_b.txt
WRITE file_a.txt 0
1 Content A.
ETIRW
WRITE file_b.txt 0
1 Content B.
ETIRW
WRITE file_a.txt 0
1 Modified A.
ETIRW
```

**Commands:**
```
UNDO file_a.txt
READ file_a.txt
READ file_b.txt
```

**Expected Output:** file_a shows "Content A.", file_b shows "Content B."

**Pass Criteria:** 
- file_a has original content
- file_b unchanged by file_a's undo

---

#### Test 30/68: Undo on Empty History- weird
**Category:** Advanced Operations  
**Description:** Test UNDO when no history exists  

**Commands:**
```
CREATE empty_history.txt
UNDO empty_history.txt
```

**Expected Output:** Error message (no history to undo)

**Pass Criteria:** 
- 'error' or 'no history' or 'nothing to undo' in output

---

#### Test 31/68: Lock Status Check- not working
**Category:** Advanced Operations  
**Description:** Test checking if file/sentence is locked  

**Setup in Terminal A:**
```
CREATE lock_test.txt
WRITE lock_test.txt 0
1 Test content.
# Don't send ETIRW yet - keep it locked
```

**Commands in Terminal B:**
```
./client_app 127.0.0.1 9090
INFO lock_test.txt
```

**Expected Output:** Shows locked status or owner info

**Pass Criteria:** 
- Indicates file or sentence is locked
- OR shows who has the lock

---

#### Test 32/68: Append to File
**Category:** Advanced Operations  
**Description:** Test appending new sentence to file  

**Setup:**
```
CREATE append_test.txt
WRITE append_test.txt 0
1 First sentence.
ETIRW
```

**Commands:**
```
WRITE append_test.txt 1
1 Second sentence appended.
ETIRW
READ append_test.txt
```

**Expected Output:** Both sentences present

**Pass Criteria:** 
- Both 'first' and 'second' in output

---

#### Test 33/68: Delete Sentence
**Category:** Advanced Operations  
**Description:** Test deleting specific sentence  

**Setup:**
```
CREATE sentence_delete.txt
WRITE sentence_delete.txt 0
1 Sentence 0.
2 Sentence 1.
3 Sentence 2.
ETIRW
```

**Commands:**
```
DELETESENTENCE sentence_delete.txt 1
READ sentence_delete.txt
```

**Expected Output:** Sentence 1 removed, 0 and 2 remain

**Pass Criteria:** 
- 'sentence 0' and 'sentence 2' present
- 'sentence 1' missing (if command exists)

---

#### Test 34/68: Word Frequency in File
**Category:** Advanced Operations  
**Description:** Test word frequency analysis  

**Setup:**
```
CREATE freq_test.txt
WRITE freq_test.txt 0
1 The cat sat on the mat and the cat was happy.
ETIRW
```

**Commands:**
```
FREQUENCY freq_test.txt the
```

**Expected Output:** "the" appears 3 times

**Pass Criteria:** 
- Shows count of 3 for "the"
- OR frequency/count information displayed

---

#### Test 35/68: Get Detailed File View
**Category:** Advanced Operations  
**Description:** Test detailed view with sentence metadata  

**Setup:**
```
CREATE detailed_view.txt
WRITE detailed_view.txt 0
1 First sentence.
2 Second sentence.
ETIRW
```

**Commands:**
```
DETAILEDVIEW detailed_view.txt
```

**Expected Output:** Sentences with indices, word counts, metadata

**Pass Criteria:** 
- Shows sentence structure
- OR more detail than regular READ

---

### Category: Hierarchical Folders (4 tests)

---

#### Test 36/68: Create Folder
**Category:** Hierarchical Folders  
**Description:** Test creating a folder  

**Commands:**
```
CREATEFOLDER projects
LIST
```

**Expected Output:** Folder "projects" in list

**Pass Criteria:** 
- 'projects' in list output
- OR 'folder' or 'directory' indication
- No error

---

#### Test 37/68: Move File to Folder
**Category:** Hierarchical Folders  
**Description:** Test moving file into folder  

**Setup:**
```
CREATE movable_file.txt
CREATEFOLDER documents
```

**Commands:**
```
MOVE movable_file.txt documents
VIEWFOLDER documents
```

**Expected Output:** movable_file.txt inside documents folder

**Pass Criteria:** 
- File appears in folder view
- OR MOVE succeeded without error

---

#### Test 38/68: View Folder Contents
**Category:** Hierarchical Folders  
**Description:** Test listing folder contents  

**Setup:**
```
CREATEFOLDER testfolder
CREATE file1.txt
CREATE file2.txt
MOVE file1.txt testfolder
MOVE file2.txt testfolder
```

**Commands:**
```
VIEWFOLDER testfolder
```

**Expected Output:** file1.txt and file2.txt listed

**Pass Criteria:** 
- At least one file shown
- OR folder view works without error

---

#### Test 39/68: Nested Folders
**Category:** Hierarchical Folders  
**Description:** Test creating nested folder structure  

**Commands:**
```
CREATEFOLDER parent
CREATEFOLDER parent/child
CREATE test.txt
MOVE test.txt parent/child
VIEWFOLDER parent/child
```

**Expected Output:** test.txt in nested folder

**Pass Criteria:** 
- Nested folders supported
- OR shows folder hierarchy
- File accessible in nested location

---

### Category: Checkpoints (4 tests)

---

#### Test 40/68: Create Checkpoint
**Category:** Checkpoints  
**Description:** Test creating file version checkpoint  

**Setup:**
```
CREATE checkpoint_test.txt
WRITE checkpoint_test.txt 0
1 Version one.
ETIRW
```

**Commands:**
```
CHECKPOINT checkpoint_test.txt v1
```

**Expected Output:** Checkpoint created confirmation

**Pass Criteria:** 
- 'success' or 'checkpoint created' in output
- No error

---

#### Test 41/68: View Checkpoint
**Category:** Checkpoints  
**Description:** Test viewing saved checkpoint  

**Setup:**
```
CREATE cp_view.txt
WRITE cp_view.txt 0
1 Original version.
ETIRW
CHECKPOINT cp_view.txt save1
WRITE cp_view.txt 0
1 Modified version.
ETIRW
```

**Commands:**
```
VIEWCHECKPOINT cp_view.txt save1
```

**Expected Output:** "Original version." from checkpoint

**Pass Criteria:** 
- Shows checkpoint content
- 'original' in output (not modified)

---

#### Test 42/68: Revert to Checkpoint
**Category:** Checkpoints  
**Description:** Test restoring file from checkpoint  

**Setup:**
```
CREATE revert_test.txt
WRITE revert_test.txt 0
1 Good version.
ETIRW
CHECKPOINT revert_test.txt good
WRITE revert_test.txt 0
1 Bad version.
ETIRW
```

**Commands:**
```
REVERT revert_test.txt good
READ revert_test.txt
```

**Expected Output:** "Good version." restored

**Pass Criteria:** 
- 'good version' in output
- 'bad version' NOT in output

---

#### Test 43/68: List Checkpoints
**Category:** Checkpoints  
**Description:** Test listing all checkpoints  

**Setup:**
```
CREATE listcp_test.txt
WRITE listcp_test.txt 0
1 Content alpha
ETIRW
CHECKPOINT listcp_test.txt alpha
WRITE listcp_test.txt 0
1 Content beta
ETIRW
CHECKPOINT listcp_test.txt beta
WRITE listcp_test.txt 0
1 Content gamma
ETIRW
CHECKPOINT listcp_test.txt gamma
```

**Commands:**
```
LISTCHECKPOINTS listcp_test.txt
```

**Expected Output:** List with alpha, beta, gamma

**Pass Criteria:** 
- At least 1 checkpoint tag shown
- OR checkpoint list displayed

---

### Category: Access Requests (4 tests)

---

#### Test 44/68: Request File Access
**Category:** Access Requests  
**Description:** Test requesting read/write permission  

**Setup as user1:**
```
CREATE request_file.txt
```

**Commands as user2 (new client):**
```
./client_app 127.0.0.1 9090
REQUESTACCESS request_file.txt -R
```

**Expected Output:** Request sent confirmation

**Pass Criteria:** 
- 'request sent' or 'pending' in output
- No error

---

#### Test 45/68: Approve Access Request
**Category:** Access Requests  
**Description:** Test owner approving access  

**Setup:**
User2 has sent REQUESTACCESS for approve_test.txt

**Commands as user1 (owner):**
```
APPROVEACCESS approve_test.txt user2 -R
```

**Expected Output:** Access granted confirmation

**Pass Criteria:** 
- 'approved' or 'granted' in output
- user2 can now access file

---

#### Test 46/68: Deny Access Request
**Category:** Access Requests  
**Description:** Test owner denying access  

**Setup:**
User2 has requested access to deny_test.txt

**Commands as user1 (owner):**
```
DENYACCESS deny_test.txt user2
```

**Expected Output:** Access denied confirmation

**Pass Criteria:** 
- 'denied' or 'rejected' in output
- user2 still cannot access file

---

#### Test 47/68: List Access Requests
**Category:** Access Requests  
**Description:** Test viewing pending requests  

**Setup:**
Multiple users have requested access to restricted.txt

**Commands as owner:**
```
LISTACCESSREQUESTS restricted.txt
```

**Expected Output:** List of pending requests

**Pass Criteria:** 
- Shows pending requests
- OR lists users requesting access

---

### Category: Efficient Search (4 tests)

---

#### Test 48/68: Efficient File Search
**Category:** Efficient Search  
**Description:** Test O(1) hash-based file search  

**Setup:**
```
CREATE searchfile0.txt
CREATE searchfile1.txt
CREATE searchfile2.txt
CREATE another_file.txt
```

**Commands:**
```
SEARCH searchfile1.txt
INFO searchfile1.txt
```

**Expected Output:** searchfile1.txt found and info displayed

**Pass Criteria:** 
- File found quickly
- Info retrieved without errors

---

#### Test 49/68: Prefix Search
**Category:** Efficient Search  
**Description:** Test searching files by prefix  

**Setup:**
```
CREATE project_report.txt
CREATE project_data.txt
CREATE project_notes.txt
```

**Commands:**
```
SEARCH PREFIX project
```

**Expected Output:** All three project_* files

**Pass Criteria:** 
- At least 1 project file found
- OR SEARCH works with fallback

---

#### Test 50/68: Search Result Caching
**Category:** Efficient Search  
**Description:** Test cache speeds up repeated searches  

**Commands:**
```
CREATE cached_file.txt
READ cached_file.txt
READ cached_file.txt
READ cached_file.txt
```

**Expected Output:** Subsequent reads should be faster (cached)

**Pass Criteria:** 
- All reads succeed
- No errors on repeated access

---

#### Test 51/68: Search Statistics
**Category:** Efficient Search  
**Description:** Test viewing search/cache statistics  

**Commands:**
```
SEARCHSTATS
```

**Expected Output:** Statistics (hit rate, cache size, searches)

**Pass Criteria:** 
- Shows some statistics
- OR 'stat', 'hit', 'cache' in output
- No error

---

### Category: Efficient Search - Cache (7 tests)

---

#### Test 52/68: Cache LRU Eviction
**Category:** Efficient Search - Cache  
**Description:** Test LRU cache evicts oldest entries  

**Setup (create 25 files):**
```
CREATE lru_file_0.txt ... CREATE lru_file_24.txt
```

**Commands (access all 25, assuming cache size < 25):**
```
READ lru_file_0.txt
READ lru_file_1.txt
...
READ lru_file_24.txt
READ lru_file_0.txt
```

**Expected Output:** All files readable, oldest evicted as needed

**Pass Criteria:** 
- All files accessible
- System handles cache capacity
- No crashes

---

#### Test 53/68: Cache Invalidation on DELETE
**Category:** Efficient Search - Cache  
**Description:** Test cache removes deleted files  

**Setup:**
```
CREATE cache_delete.txt
READ cache_delete.txt
```

**Commands:**
```
DELETE cache_delete.txt
READ cache_delete.txt
```

**Expected Output:** Second READ fails (file deleted, cache invalidated)

**Pass Criteria:** 
- 'error' or 'not found' on second READ
- Cache doesn't return stale entry

---

#### Test 54/68: Cache Warmup
**Category:** Efficient Search - Cache  
**Description:** Test initial cache population  

**Setup:**
```
CREATE warmup1.txt
CREATE warmup2.txt
CREATE warmup3.txt
```

**Commands:**
```
READ warmup1.txt
READ warmup2.txt
READ warmup3.txt
```

**Expected Output:** All files loaded and cached

**Pass Criteria:** 
- All files readable
- Cold start handled gracefully

---

#### Test 55/68: Cache Concurrent Access
**Category:** Efficient Search - Cache  
**Description:** Test cache thread-safety  

**Setup in Terminal A:**
```
CREATE concurrent_cache.txt
```

**Commands - Multiple terminals simultaneously:**

**Terminals A, B, C (all at same time):**
```
READ concurrent_cache.txt
```

**Expected Output:** All terminals get data

**Pass Criteria:** 
- No crashes
- All reads succeed
- Thread-safe cache access

---

#### Test 56/68: Cache Hit Rate Metrics
**Category:** Efficient Search - Cache  
**Description:** Test cache tracks hit/miss rates  

**Setup:**
```
CREATE hitrate_0.txt ... CREATE hitrate_4.txt
```

**Commands (access pattern: 0,1,0,2,0,3,0):**
```
READ hitrate_0.txt
READ hitrate_1.txt
READ hitrate_0.txt
READ hitrate_2.txt
READ hitrate_0.txt
READ hitrate_3.txt
READ hitrate_0.txt
SEARCHSTATS
```

**Expected Output:** ~43% hit rate (3 hits / 7 accesses)

**Pass Criteria:** 
- SEARCHSTATS shows hit rate
- OR 'hit', 'miss', 'cache' in stats

---

#### Test 57/68: Cache Update on WRITE
**Category:** Efficient Search - Cache  
**Description:** Test cache reflects file modifications  

**Setup:**
```
CREATE write_cache_test.txt
WRITE write_cache_test.txt 0
1 Original content
ETIRW
READ write_cache_test.txt
```

**Commands:**
```
WRITE write_cache_test.txt 0
1 Modified content after cache
ETIRW
READ write_cache_test.txt
```

**Expected Output:** "Modified content" (not stale "Original")

**Pass Criteria:** 
- Shows updated content
- Cache invalidated or refreshed
- No stale data

---

#### Test 58/68: Cache Cold Start Performance
**Category:** Efficient Search - Cache  
**Description:** Test empty cache handles misses  

**Commands:**
```
CREATE cold_start.txt
READ cold_start.txt
```

**Expected Output:** File accessible despite cache miss

**Pass Criteria:** 
- File readable
- Cache miss handled gracefully
- No errors

---

### Category: Fault Tolerance (3 tests)

---

#### Test 59/68: File Replication
**Category:** Fault Tolerance  
**Description:** Test files replicated across multiple SS  

**Setup:**
```
CREATE replicated_file.txt
WRITE replicated_file.txt 0
1 This should be replicated.
ETIRW
INFO replicated_file.txt
```

**Commands:**
```
INFO replicated_file.txt
```

**Expected Output:** Shows file on multiple storage servers

**Pass Criteria:** 
- Mentions multiple SS locations
- OR 'replicated' or 'backup' in info

---

#### Test 60/68: Storage Server Failure Detection
**Category:** Fault Tolerance  
**Description:** Test NM detects SS failure  

**Setup:**
- Create file on SS1
- Stop SS1 (Ctrl+C in SS1 terminal)
- Wait 5 seconds

**Commands:**
```
LIST
```

**Expected Output:** System still responds, might show SS1 down

**Pass Criteria:** 
- No system crash
- NM handles SS failure
- OR error indicates SS unavailable

---

#### Test 61/68: Storage Server Recovery
**Category:** Fault Tolerance  
**Description:** Test recovering after SS restart  

**Setup:**
- Stop SS1 (Ctrl+C)
- Restart SS1:
```
./ss SS1 127.0.0.1 8081 9081 127.0.0.1 8080 ./storage_ss1
```

**Commands:**
```
LIST
INFO fault_test.txt
```

**Expected Output:** SS1 files accessible again

**Pass Criteria:** 
- SS1 re-registers with NM
- Files become available
- System recovers gracefully

---

### Category: Data Persistence (7 tests)

---

#### Test 62/68: File Persistence
**Category:** Data Persistence  
**Description:** Test files remain accessible  

**Setup:**
```
CREATE persist_file.txt
WRITE persist_file.txt 0
1 This content should persist
ETIRW
```

**Commands:**
```
READ persist_file.txt
# Wait 5 seconds
READ persist_file.txt
```

**Expected Output:** Same content both times

**Pass Criteria:** 
- Content readable both times
- No data loss

---

#### Test 63/68: Metadata Persistence
**Category:** Data Persistence  
**Description:** Test file metadata survives  

**Setup as user1:**
```
CREATE meta_persist.txt
ADDACCESS -R meta_persist.txt user2
INFO meta_persist.txt
```

**Commands (after waiting):**
```
INFO meta_persist.txt
```

**Expected Output:** Ownership and ACL information still present

**Pass Criteria:** 
- Owner info shown
- OR access info persists

---

#### Test 64/68: Content Integrity After Writes
**Category:** Data Persistence  
**Description:** Test multiple writes maintain integrity  

**Commands:**
```
CREATE integrity_test.txt
WRITE integrity_test.txt 0
1 First sentence here.
ETIRW
WRITE integrity_test.txt 0
1 Second sentence here.
ETIRW
WRITE integrity_test.txt 0
1 Third sentence here.
ETIRW
READ integrity_test.txt
```

**Expected Output:** All three sentences present

**Pass Criteria:** 
- At least 1 sentence present
- File readable without errors

---

#### Test 65/68: Folder Structure Persistence
**Category:** Data Persistence  
**Description:** Test folders persist  

**Setup:**
```
CREATEFOLDER persist_folder
CREATE folder_file.txt
MOVE folder_file.txt persist_folder
VIEWFOLDER persist_folder
```

**Commands (after waiting):**
```
VIEWFOLDER persist_folder
```

**Expected Output:** File still in folder

**Pass Criteria:** 
- Folder structure intact
- File accessible in folder

---

#### Test 66/68: Checkpoint Persistence
**Category:** Data Persistence  
**Description:** Test checkpoints remain accessible  

**Setup:**
```
CREATE cp_persist.txt
WRITE cp_persist.txt 0
1 Checkpoint content that should persist
ETIRW
CHECKPOINT cp_persist.txt persistent_tag
WRITE cp_persist.txt 0
1 Modified content after checkpoint
ETIRW
```

**Commands:**
```
LISTCHECKPOINTS cp_persist.txt
VIEWCHECKPOINT cp_persist.txt persistent_tag
```

**Expected Output:** Checkpoint accessible with original content

**Pass Criteria:** 
- Checkpoint tag listed
- OR viewable without error

---

#### Test 67/68: ACL Persistence
**Category:** Data Persistence  
**Description:** Test access permissions persist  

**Setup as user1:**
```
CREATE acl_persist.txt
ADDACCESS -R acl_persist.txt user2
```

**Commands as user2 (immediately):**
```
# New client as user2
READ acl_persist.txt
# Exit and start new client again as user2
READ acl_persist.txt
```

**Expected Output:** Access works both times

**Pass Criteria:** 
- user2 can read both times
- Permissions persist

---

#### Test 68/68: Large File Persistence
**Category:** Data Persistence  
**Description:** Test large file integrity  

**Commands:**
```
CREATE large_persist.txt
WRITE large_persist.txt 0
1 Sentence 1 content.
2 Sentence 2 content.
3 Sentence 3 content.
4 Sentence 4 content.
5 Sentence 5 content.
6 Sentence 6 content.
7 Sentence 7 content.
8 Sentence 8 content.
9 Sentence 9 content.
10 Sentence 10 content.
ETIRW
READ large_persist.txt
```

**Expected Output:** At least 5 sentences present

**Pass Criteria:** 
- ≥50% of sentences readable
- File accessible without errors

---

## 🔍 Testing Tips

### Quick Verification
```bash
# After each test, check:
1. No segfaults or crashes
2. Output makes sense
3. Expected behavior observed
```

### Common Issues
- **Timeout:** Increase sleep time between commands
- **Permission errors:** Start new client for different users
- **File not found:** Check storage directories exist
- **Server crash:** Restart servers and try again

### Testing Multiple Clients
```bash
# Terminal 6
./client_app 127.0.0.1 9090
# (acts as user_A)

# Terminal 7
./client_app 127.0.0.1 9090
# (acts as user_B)
```

### Testing with 4 Storage Servers
For better concurrency testing, use all 4 SS instances. This allows:
- Better replication testing
- More fault tolerance scenarios
- Higher concurrent load

---

## 📊 Scoring Checklist

After testing all 68 cases, count:
- ✅ **Passed tests** - Feature works as expected
- ⚠️ **Partial pass** - Feature works but with issues
- ❌ **Failed tests** - Feature not working or not implemented

### Expected Marks Distribution:
- Basic Operations (14 tests): ~40 marks
- Write Operations (10 tests): ~30 marks
- Advanced Operations (11 tests): ~30 marks
- Hierarchical Folders (4 tests): 10 marks
- Checkpoints (4 tests): 15 marks
- Access Requests (4 tests): 5 marks
- Efficient Search (11 tests): 15 marks
- Fault Tolerance (3 tests): 15 marks
- Data Persistence (7 tests): 10 marks

**Total: ~200 marks**

---

## 🎯 Quick Start Commands

### Full Setup (All 4 SS):
```bash
# Terminal 1: Name Server
./nm 8080 9090

# Terminal 2-5: Storage Servers
./ss SS1 127.0.0.1 8081 9081 127.0.0.1 8080 ./storage_ss1
./ss SS2 127.0.0.1 8082 9082 127.0.0.1 8080 ./storage_ss2
./ss SS3 127.0.0.1 8083 9083 127.0.0.1 8080 ./storage_ss3
./ss SS4 127.0.0.1 8084 9084 127.0.0.1 8080 ./storage_ss4

# Terminal 6+: Clients
./client_app 127.0.0.1 9090
```

### Minimal Setup (2 SS):
```bash
# Terminal 1: Name Server
./nm 8080 9090

# Terminal 2-3: Storage Servers
./ss SS1 127.0.0.1 8081 9081 127.0.0.1 8080 ./storage_ss1
./ss SS2 127.0.0.1 8082 9082 127.0.0.1 8080 ./storage_ss2

# Terminal 4+: Clients
./client_app 127.0.0.1 9090
```

---

**Happy Testing! 🚀**
