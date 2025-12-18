# Docs++ Comprehensive Test Framework

## 🎯 What This Does

This test framework **automatically tests your Docs++ implementation** without modifying any of your code. It:

- ✅ **Runs 18+ automated tests** covering all major features
- ✅ **Provides detailed pass/fail analysis** with specific error messages
- ✅ **Suggests concrete fixes** for each failure
- ✅ **Manages servers automatically** (start/stop/restart)
- ✅ **Generates comprehensive reports** with scoring estimates
- ✅ **Never touches your source code** - completely non-invasive

## 🚀 Quick Start (3 Steps)

### Step 1: Build Your Project
```bash
cd /home/Tj/Desktop/osn/course-project-quantumpackets/TJ
make clean && make
```

### Step 2: Run Tests
```bash
# Run all tests
python3 test_framework/test_runner.py

# OR use the quick script
./test_framework/quick_test.sh
```

### Step 3: Review Results
```
📊 Results:
  Total Tests:   18
  ✓ Passed:      15 (83.3%)
  ✗ Failed:      3
  
❌ Failed Tests:
  • Write to File
    Expected: Write successful and content readable
    Actual:   Content not found
    Suggestions:
      - Check if SS persists writes to disk
      - Verify sentence parsing logic
```

## 📦 What's Included

```
test_framework/
├── test_runner.py          # Main test orchestrator (800+ lines)
├── quick_test.sh           # Quick access script
├── analyze_failures.py     # Detailed failure analysis
├── README_TESTING.md       # Complete documentation
├── TEST_CHECKLIST.md       # Coverage checklist
└── test_results/           # Test output (auto-created)
    └── test_run_*.log
```

## 🧪 Test Coverage

### Automated Tests (18 tests)

| Category | Tests | Marks | Coverage |
|----------|-------|-------|----------|
| Basic File Operations | 5 | ~40 | CREATE, VIEW, READ, DELETE |
| Write Operations | 3 | ~30 | WRITE, Multiple, Delimiters |
| Advanced Operations | 6 | ~90 | UNDO, INFO, STREAM, LIST, ACCESS, EXEC |
| Concurrency | 1 | ~10 | Sentence locking |
| System Requirements | 3 | ~40 | Errors, Logging, Persistence |
| **TOTAL** | **18** | **~210** | **All core features** |

## 🎮 Usage Examples

### Run All Tests
```bash
python3 test_framework/test_runner.py
```

### Run by Category
```bash
# Basic operations only
python3 test_framework/test_runner.py --category "Basic"

# Write operations
python3 test_framework/test_runner.py --category "Write"

# Advanced features
python3 test_framework/test_runner.py --category "Advanced"
```

### Verbose Mode (for debugging)
```bash
python3 test_framework/test_runner.py --verbose
```

### Using Quick Script
```bash
# Shortcuts for common scenarios
./test_framework/quick_test.sh all       # All tests
./test_framework/quick_test.sh basic     # Basic only
./test_framework/quick_test.sh write     # Write only
./test_framework/quick_test.sh verbose   # Debug mode
./test_framework/quick_test.sh build     # Rebuild + test
```

## 🔍 Understanding Results

### Test Status
- **✓ PASS** - Test passed completely
- **✗ FAIL** - Test failed with suggestions
- **○ SKIP** - Requires manual verification
- **⚠ ERROR** - Test error (usually server crash)

### Example Output
```
[1/18] Running: Create File...
  ✓ [PASS] Create File (0.34s)

[2/18] Running: Write to File...
  ✗ [FAIL] Write to File (0.45s)
    💡 Check if SS persists writes to disk
    💡 Verify sentence parsing logic

======================================================================
 TEST SUMMARY
======================================================================

📊 Results:
  Total Tests:   18
  ✓ Passed:      15 (83.3%)
  ✗ Failed:      3
  ⏱ Duration:     12.34s

📂 By Category:
  Basic File Operations           5/ 5 (100.0%)
  Write Operations                2/ 3 ( 66.7%)
  Advanced Operations             5/ 6 ( 83.3%)

📄 Detailed report saved to: test_results/test_run_20251112_143022.log
```

## 🛠️ Fixing Failures

### Step 1: Identify the Problem
Each failure shows:
- **Expected behavior** - What should happen
- **Actual behavior** - What actually happened
- **Error message** - Clear problem description
- **Suggestions** - 2-3 specific fixes

### Step 2: Use the Analyzer
```bash
# Get detailed analysis for a specific failure
python3 test_framework/analyze_failures.py "Write to File"
```

Output:
```
🔍 Common Symptoms:
  • Write failed
  • Content not readable
  • Sentence index error

✅ Debugging Checklist:
  1. Verify sentence structure in FileData
  2. Check sentence parsing in parse_file_to_sentences()
  3. Confirm word index insertion logic
  4. Verify ETIRW terminates write properly

📁 Code Locations to Check:
  • client/client.c: cmd_write()
  • storage_server/storage_server.c: write_to_sentence()

💻 Implementation Example:
// Before write:
create_backup(ss, filename);
...
```

### Step 3: Fix and Re-test
```bash
# Make your fix in the code
vim storage_server/storage_server.c

# Rebuild
make

# Re-run specific category
./test_framework/quick_test.sh write
```

## 📊 Scoring Estimate

**Estimated Score = (Passed / Total) × 200**

| Pass Rate | Tests | Est. Score | Grade |
|-----------|-------|------------|-------|
| 100% | 18/18 | ~200/200 | A+ |
| 90% | 16/18 | ~180/200 | A |
| 80% | 14/18 | ~160/200 | B+ |
| 70% | 12/18 | ~140/200 | B |
| 60% | 11/18 | ~120/200 | C+ |

*Note: Manual verification (persistence, concurrency) may affect final score*

## 🐛 Troubleshooting

### Problem: Servers Won't Start
```
❌ Name Server failed to start
```

**Solutions:**
```bash
# Check if ports are in use
lsof -i :8080
lsof -i :9090

# Kill existing processes
pkill -f './nm'
pkill -f './ss'

# Check compilation
make clean && make

# Check executable exists
ls -la nm ss client_app
```

### Problem: All Tests Fail
```
✗ Failed: 18/18
```

**Solutions:**
1. Servers not starting → Check build
2. Client can't connect → Check ports
3. Protocol mismatch → Review message types
4. Check logs: `cat name_server/nm_logs.txt`

### Problem: Tests Timeout
```
Error: Command timeout
```

**Solutions:**
```python
# Edit test_runner.py, increase timeout
class Config:
    COMMAND_TIMEOUT = 10  # Increase from 5 to 10
    SERVER_STARTUP_DELAY = 5  # Increase from 3 to 5
```

### Problem: Tests Hang
```
[5/18] Running: Read File...
(hangs forever)
```

**Solutions:**
- Run with verbose: `--verbose`
- Check for deadlocks in server
- Look for infinite loops
- Check if client waiting for response that never comes

## 📚 Documentation

| File | Purpose |
|------|---------|
| `README_TESTING.md` | Complete documentation with examples |
| `TEST_CHECKLIST.md` | Coverage checklist, what each test validates |
| `analyze_failures.py` | Detailed failure analysis tool |
| `test_runner.py` | Main test framework (read for customization) |

## 🎯 Common Test Failures & Fixes

### CREATE fails
```
✗ [FAIL] Create File
```
**Check:**
- NM receives CREATE command
- NM forwards to SS (MSG_SS_CREATE)
- SS creates file on disk
- File appears in VIEW

### WRITE fails
```
✗ [FAIL] Write to File
```
**Check:**
- Sentence parsing (. ! ? delimiters)
- Word index insertion logic
- File persistence after write
- ETIRW terminator handling

### READ returns empty
```
✗ [FAIL] Read File
Expected: File content
Actual: (empty)
```
**Check:**
- Client-SS direct connection
- SS loads file from disk
- Content serialization
- Sentence reconstruction

### UNDO not working
```
✗ [FAIL] Undo Last Change
```
**Check:**
- Backup created before write
- Backup stores full sentence structure
- Undo restores from backup
- Only one level of undo

### ACCESS control missing
```
✗ [FAIL] Access Control
```
**Check:**
- FileACL structure in NM
- ACL updated on ADDACCESS/REMACCESS
- Permission checked before operations
- Owner always has full access

## 🔧 Customization

### Add New Test
Edit `test_runner.py`:

```python
class TestMyFeature(TestCase):
    def __init__(self):
        super().__init__("My Feature", "My Category", "Description")
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        commands = ["MY_COMMAND"]
        result = client.execute_commands(commands)
        
        if "success" in result['output'].lower():
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                error_message="What went wrong",
                suggestions=["How to fix"]
            )

# Add to TestSuite._initialize_tests():
TestMyFeature(),
```

### Adjust Configuration
Edit `test_runner.py`:

```python
class Config:
    NM_IP = "127.0.0.1"           # Your NM IP
    NM_CLIENT_PORT = 9090         # Your NM port
    COMMAND_TIMEOUT = 5           # Timeout per command
    SERVER_STARTUP_DELAY = 3      # Wait after server start
```

### Change Storage Paths
Edit your `start_servers.sh` and `test_runner.py` Config to match.

## 📈 Best Practices

### During Development
1. **Run tests frequently** - After each feature
2. **Fix failures immediately** - Don't accumulate
3. **Use verbose mode** - When debugging
4. **Check logs** - Server logs show internals

### Before Submission
1. **Run full suite** - `python3 test_framework/test_runner.py`
2. **Get 100% pass rate** - Or close to it
3. **Manual checks** - Persistence, real concurrency
4. **Review logs** - Ensure proper logging
5. **Clean build** - `make clean && make && test`

## 🤝 Support

### If Test Framework Has Issues
1. Check Python version: `python3 --version` (need 3.6+)
2. Check your code compiles: `make clean && make`
3. Run with verbose: `--verbose`
4. Check test_results/ logs

### If Your Code Has Issues
1. Use analyzer: `python3 analyze_failures.py "Test Name"`
2. Check server logs: `cat name_server/nm_logs.txt`
3. Add debug prints in your code
4. Test manually: `./client_app 127.0.0.1 9090`

## 📝 Summary

This comprehensive test framework:

✅ **Tests everything** - 18 automated tests covering all features
✅ **Zero code changes** - Completely non-invasive
✅ **Clear feedback** - Exact problems and fixes
✅ **Easy to use** - One command to run
✅ **Professional** - Industry-standard testing approach

**Run it now:**
```bash
python3 test_framework/test_runner.py
```

Good luck with your implementation! 🚀
