# Getting Started with Docs++ Test Framework

## 🎯 What You Have

A **complete, professional-grade testing framework** for your Docs++ project that:

✅ **Automatically tests 18 core features** without touching your code
✅ **Provides detailed failure analysis** with specific fixes
✅ **Manages servers** (start/stop/restart automatically)
✅ **Generates comprehensive reports** with scoring estimates
✅ **Saves hours of manual testing time**

## 🚀 5-Minute Quick Start

### 1. Build Your Project
```bash
cd /home/Tj/Desktop/osn/course-project-quantumpackets/TJ
make clean && make
```

### 2. Run Tests
```bash
# Easiest method:
python3 test_framework/test_runner.py

# OR use quick script:
./test_framework/quick_test.sh
```

### 3. See Results
```
📊 Results:
  Total Tests:   18
  ✓ Passed:      15 (83.3%)
  ✗ Failed:      3
  
Estimated Score: ~166/200 marks
```

### 4. Fix Failures
```bash
# Get detailed help for a failure:
python3 test_framework/analyze_failures.py "Write to File"

# Make your fix in the code

# Re-run tests
./test_framework/quick_test.sh write
```

## 📁 What's in test_framework/

```
test_framework/
├── test_runner.py              ⭐ Main test engine (800+ lines)
├── quick_test.sh               ⭐ Easy shortcut commands
├── analyze_failures.py         ⭐ Detailed failure analysis
├── summary.py                  📊 View test history
├── test_config.py              ⚙️  Customize settings
├── README.md                   📖 Main documentation
├── README_TESTING.md           📖 Complete guide
├── TEST_CHECKLIST.md           📋 Coverage checklist
└── GETTING_STARTED.md          🎓 This file
```

**You mainly need: test_runner.py and quick_test.sh**

## 🎮 Common Commands

```bash
# Run all tests
python3 test_framework/test_runner.py

# Run specific categories
python3 test_framework/test_runner.py --category "Basic"
python3 test_framework/test_runner.py --category "Write"
python3 test_framework/test_runner.py --category "Advanced"

# Debug mode (see all commands/responses)
python3 test_framework/test_runner.py --verbose

# Quick shortcuts
./test_framework/quick_test.sh all       # All tests
./test_framework/quick_test.sh basic     # Basic only
./test_framework/quick_test.sh write     # Write only
./test_framework/quick_test.sh verbose   # Debug mode
./test_framework/quick_test.sh build     # Rebuild + test

# Analyze a failure
python3 test_framework/analyze_failures.py "Test Name"

# View test history
python3 test_framework/summary.py
```

## 📊 What Gets Tested

### ✅ Automatically Tested (18 tests)

| Feature | Marks | Status |
|---------|-------|--------|
| **Basic Operations** | ~40 | ✓ Auto |
| - CREATE file | ~10 | ✓ |
| - VIEW files | ~10 | ✓ |
| - VIEW with flags (-a, -l, -al) | ~10 | ✓ |
| - READ file | ~10 | ✓ |
| - DELETE file | ~10 | ✓ |
| **Write Operations** | ~30 | ✓ Auto |
| - WRITE to file | ~10 | ✓ |
| - Multiple writes | ~10 | ✓ |
| - Sentence delimiters (. ! ?) | ~10 | ✓ |
| **Advanced Operations** | ~90 | ✓ Auto |
| - UNDO changes | ~15 | ✓ |
| - INFO (file metadata) | ~10 | ✓ |
| - STREAM (word-by-word) | ~15 | ✓ |
| - LIST users | ~10 | ✓ |
| - ADDACCESS/REMACCESS | ~15 | ✓ |
| - EXEC (shell commands) | ~15 | ✓ |
| **System Requirements** | ~40 | ✓ Auto |
| - Error handling | ~5 | ✓ |
| - Logging | ~5 | ✓ |
| - Data persistence | ~10 | ○ Manual |
| - Access control | ~5 | ✓ |
| - Efficient search | ~15 | ○ Manual |

### ⚠️ Manual Verification Needed

- **Data Persistence** - Restart SS, check files still exist
- **Efficient Search** - Check code uses HashMap/Trie (not linear search)
- **Real Concurrency** - Run multiple clients simultaneously

## 🔧 Fixing Common Issues

### ❌ Servers Won't Start
```
❌ Name Server failed to start
```
**Fix:**
```bash
# Check ports
lsof -i :8080
lsof -i :9090

# Kill existing
pkill -f './nm'
pkill -f './ss'

# Rebuild
make clean && make
```

### ❌ All Tests Fail
**Likely:** Servers not starting or protocol mismatch

**Fix:**
1. Check `make` completes without errors
2. Verify executables exist: `ls -la nm ss client_app`
3. Run manually: `./nm 8080 9090` in one terminal
4. Check logs: `cat name_server/nm_logs.txt`

### ❌ Tests Timeout
```
Error: Command timeout
```
**Fix:** Edit `test_runner.py`:
```python
class Config:
    COMMAND_TIMEOUT = 10  # Increase from 5
```

### ❌ CREATE Fails
```
✗ [FAIL] Create File
```
**Fix:**
1. Check NM receives CREATE command
2. Verify NM forwards to SS
3. Confirm SS creates file on disk
4. Check file appears in VIEW

**Analyze:**
```bash
python3 test_framework/analyze_failures.py "Create File"
```

### ❌ WRITE Fails
```
✗ [FAIL] Write to File
Expected: Content readable
Actual: Empty
```
**Fix:**
1. Check sentence parsing (. ! ? delimiters)
2. Verify word index insertion
3. Ensure file saved to disk after write
4. Check ETIRW terminates properly

**Code locations:**
- `storage_server/storage_server.c: write_to_sentence()`
- `storage_server/storage_server.c: save_file_to_disk()`

## 📈 Typical Workflow

### During Development

```bash
# 1. Implement a feature
vim storage_server/storage_server.c

# 2. Build
make

# 3. Test that category
./test_framework/quick_test.sh write

# 4. If failed, analyze
python3 test_framework/analyze_failures.py "Write to File"

# 5. Fix and repeat
```

### Before Submission

```bash
# 1. Full test
python3 test_framework/test_runner.py

# 2. Check report
cat test_results/test_run_*.log

# 3. Fix all failures
# (use analyzer for each)

# 4. Manual checks
# - Restart SS, verify persistence
# - Check code for efficient search
# - Test real concurrency

# 5. Final test
./test_framework/quick_test.sh clean  # Rebuild + test
```

## 🎓 Understanding Results

### Good Result (80%+)
```
📊 Results:
  Total Tests:   18
  ✓ Passed:      15 (83.3%)
  ✗ Failed:      3
  
Estimated Score: ~166/200 marks
```
**Action:** Fix the 3 failures, should get to 90%+

### Needs Work (60-80%)
```
📊 Results:
  Total Tests:   18
  ✓ Passed:      12 (66.7%)
  ✗ Failed:      6
  
Estimated Score: ~133/200 marks
```
**Action:** Focus on basic operations first, then advanced

### Major Issues (<60%)
```
📊 Results:
  Total Tests:   18
  ✓ Passed:      8 (44.4%)
  ✗ Failed:      10
  
Estimated Score: ~88/200 marks
```
**Action:** Core functionality broken, check:
1. Servers starting properly?
2. Client-NM-SS communication working?
3. Basic CREATE/READ/WRITE working?

## 💡 Pro Tips

### 1. Use Verbose Mode for Debugging
```bash
python3 test_framework/test_runner.py --verbose
```
Shows exact commands sent and responses received.

### 2. Test Incrementally
Don't implement everything then test. Test after each feature:
```bash
# Just added CREATE? Test it:
./test_framework/quick_test.sh basic

# Just added WRITE? Test it:
./test_framework/quick_test.sh write
```

### 3. Use the Analyzer
Every failure comes with:
- Symptoms
- Debugging checklist
- Code locations to check
- Implementation examples

```bash
python3 test_framework/analyze_failures.py "Your Failed Test"
```

### 4. Check Logs
Your server logs show what's actually happening:
```bash
tail -f name_server/nm_logs.txt
tail -f storage_ss1/ss_logs.txt
```

### 5. Test Manually Too
Run your client manually to understand behavior:
```bash
./client_app 127.0.0.1 9090
> testuser
> CREATE test.txt
> WRITE test.txt 0
> 1 Hello world.
> ETIRW
> READ test.txt
```

## 🆘 Getting Help

### Test Framework Issues
1. Check Python version: `python3 --version` (need 3.6+)
2. Try verbose mode: `--verbose`
3. Check test_results/ logs
4. Make sure your code compiles

### Your Code Issues
1. Run analyzer: `analyze_failures.py "Test Name"`
2. Check server logs
3. Add debug prints in your code
4. Test manually with client_app
5. Review protocol message types

## 🎯 Success Checklist

Before considering yourself done:

- [ ] All 18 automated tests pass
- [ ] Manual persistence test (restart SS, files survive)
- [ ] Efficient search in code (HashMap/Trie, not linear)
- [ ] Error handling for all edge cases
- [ ] Logging works (check log files)
- [ ] Code compiles without warnings
- [ ] Multiple clients can connect simultaneously
- [ ] Clean build: `make clean && make && test`

## 📚 Next Steps

1. **Right Now:** Run your first test
   ```bash
   python3 test_framework/test_runner.py
   ```

2. **Next 10 Minutes:** Review results, understand what passed/failed

3. **Next Hour:** Fix one failure using the analyzer

4. **Next Day:** Get to 80%+ pass rate

5. **Before Deadline:** Get to 95%+ pass rate + manual checks

## 🎉 Summary

You now have:
- ✅ Comprehensive automated testing
- ✅ Detailed failure analysis
- ✅ Clear path to fixing issues
- ✅ Professional-grade tooling
- ✅ Time-saving automation

**Just run:**
```bash
python3 test_framework/test_runner.py
```

**And let the framework guide you to success!** 🚀

---

*Questions? Check the other documentation files:*
- `README.md` - Main docs
- `TEST_CHECKLIST.md` - What each test checks
- `README_TESTING.md` - Complete guide
