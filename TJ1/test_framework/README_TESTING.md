# Docs++ Comprehensive Test Framework

## Overview

This test framework provides automated testing for your Docs++ distributed file system without modifying any of your source code. It includes:

- **18+ Test Cases** covering all major functionalities
- **Detailed Pass/Fail Analysis** with specific error messages
- **Actionable Suggestions** for fixing failures
- **Category-based Testing** to focus on specific features
- **Automated Server Management** (start/stop/restart)
- **Comprehensive Reporting** with both console and file output

## Quick Start

### 1. Build Your Project

```bash
cd /home/Tj/Desktop/osn/course-project-quantumpackets/TJ
make clean
make
```

### 2. Run All Tests

```bash
python3 test_framework/test_runner.py
```

### 3. Run Specific Category

```bash
# Test only write operations
python3 test_framework/test_runner.py --category "Write"

# Test only basic file operations
python3 test_framework/test_runner.py --category "Basic"

# Test only advanced operations
python3 test_framework/test_runner.py --category "Advanced"
```

### 4. Verbose Mode

```bash
# See detailed command/response output
python3 test_framework/test_runner.py --verbose
```

## Test Categories

### 1. Basic File Operations (5 tests)
- ✓ Create File
- ✓ View Files
- ✓ View Files with Flags (-a, -l, -al)
- ✓ Read File
- ✓ Delete File

### 2. Write Operations (3 tests)
- ✓ Write to File
- ✓ Multiple Writes in Single Session
- ✓ Write with Sentence Delimiters (. ! ?)

### 3. Advanced Operations (6 tests)
- ✓ Undo Last Change
- ✓ File Information
- ✓ Stream File Content
- ✓ List Users
- ✓ Access Control (ADDACCESS/REMACCESS)
- ✓ Execute File as Shell Commands

### 4. Concurrency (1 test)
- ✓ Concurrent Write Access

### 5. System Requirements (3 tests)
- ✓ Error Handling
- ✓ Data Persistence
- ✓ Logging System

## Understanding Test Results

### Test Status Symbols
- ✓ **PASS**: Test passed successfully
- ✗ **FAIL**: Test failed with actionable feedback
- ○ **SKIP**: Test skipped (manual verification needed)
- ⚠ **ERROR**: Test encountered an error (likely server crash)

### Sample Output

```
🚀 Starting test environment...
  Starting Name Server on ports 8080/9090...
  ✓ Name Server started (PID: 12345)
  Starting Storage Server SS1...
  ✓ Storage Server SS1 started (PID: 12346)
  Starting Storage Server SS2...
  ✓ Storage Server SS2 started (PID: 12347)
✅ All servers started successfully!

📋 Running 18 tests

[1/18] Running: Create File...
  ✓ [PASS] Create File (0.34s)
[2/18] Running: View Files...
  ✓ [PASS] View Files (0.28s)
[3/18] Running: Write to File...
  ✗ [FAIL] Write to File (0.45s)
    💡 Check if SS persists writes to disk
    💡 Verify sentence parsing logic

======================================================================
 TEST SUMMARY
======================================================================

📊 Results:
  Total Tests:   18
  ✓ Passed:      15 (83.3%)
  ✗ Failed:      2
  ○ Skipped:     1
  ⚠ Errors:      0
  ⏱ Duration:     12.34s

📂 By Category:
  Basic File Operations           5/ 5 (100.0%)
  Write Operations                2/ 3 ( 66.7%)
  Advanced Operations             5/ 6 ( 83.3%)
  Concurrency                     1/ 1 (100.0%)
  System Requirements             2/ 3 ( 66.7%)

❌ Failed Tests:

  • Write to File
    Expected: Write successful and content readable
    Actual:   Content not found: (empty)
    Error:    Write succeeded but content not readable
    Suggestions:
      - Check if SS persists writes to disk
      - Verify sentence parsing logic
      - Check file locking during write

📄 Detailed report saved to: test_results/test_run_20251112_143022.log
```

## Interpreting Failures

Each failure includes:

1. **Expected Behavior**: What the test expected to see
2. **Actual Behavior**: What actually happened
3. **Error Message**: Clear description of the problem
4. **Suggestions**: 2-3 specific fixes to try

### Common Issues and Fixes

#### ❌ Server Startup Failures

```
❌ Name Server failed to start
```

**Fixes:**
- Check if ports 8080, 9090 are already in use: `lsof -i :8080`
- Verify executable exists: `ls -la nm`
- Check for compilation errors: `make clean && make`
- Review server logs: `cat name_server/nm_logs.txt`

#### ❌ CREATE Command Fails

```
✗ [FAIL] Create File
Error: File creation failed
```

**Fixes:**
- Check NM can communicate with SS
- Verify storage directory permissions: `ls -la storage_ss1/`
- Check NM logs for CREATE command handling
- Ensure SS registration successful

#### ❌ WRITE Command Fails

```
✗ [FAIL] Write to File
Error: Write succeeded but content not readable
```

**Fixes:**
- Verify SS persists writes to disk immediately
- Check sentence parsing logic in `storage_server.c`
- Ensure file locking during write operations
- Test word index and sentence index handling

#### ❌ Access Control Not Working

```
✗ [FAIL] Access Control
Error: ADDACCESS command not working
```

**Fixes:**
- Implement ACL (Access Control List) in NM
- Store permissions for each file/user pair
- Check permissions before allowing operations
- Support -R (read) and -W (write) flags

#### ❌ Logging Missing

```
✗ [FAIL] Logging System
Error: Logging not implemented
```

**Fixes:**
- Create log files: `nm_logs.txt`, `ss_logs.txt`
- Log all requests, responses, and errors
- Include timestamps, IPs, ports, usernames
- Flush logs regularly: `fflush(log_file)`

## Advanced Usage

### Run Tests and Keep Servers Running

```bash
# Useful for manual debugging after tests
python3 test_framework/test_runner.py --keep-servers
```

Then connect manually:
```bash
./client_app 127.0.0.1 9090
```

### Create Custom Test Cases

Add to `test_runner.py`:

```python
class TestMyFeature(TestCase):
    def __init__(self):
        super().__init__(
            "My Custom Test",
            "Custom Category",
            "Description of what this tests"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # Your test logic
        commands = ["YOUR COMMAND HERE"]
        result = client.execute_commands(commands)
        
        if "expected_output" in result['output']:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Expected behavior",
                actual=result['output'][:200]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Expected behavior",
                actual=result['output'][:200],
                error_message="What went wrong",
                suggestions=["How to fix it"]
            )
```

Then add to `TestSuite._initialize_tests()`:
```python
TestMyFeature(),
```

### Filter Tests by Name

Edit `test_runner.py` and comment out tests you don't want:

```python
def _initialize_tests(self) -> List[TestCase]:
    tests = [
        TestCreateFile(),
        # TestViewFiles(),  # Commented out
        TestReadFile(),
    ]
    return tests
```

## Test Results Directory

All test runs are saved to `test_results/`:

```
test_results/
├── test_run_20251112_143022.log  # Detailed report
├── test_run_20251112_151533.log
└── test_run_20251112_160045.log
```

Each log contains:
- Complete test results
- Expected vs. actual output
- Error messages and suggestions
- Timestamps and duration

## Troubleshooting

### Tests Hang or Timeout

**Problem:** Tests get stuck waiting for response

**Solutions:**
- Increase timeout: Edit `Config.COMMAND_TIMEOUT` in `test_runner.py`
- Check if servers are responsive: `ps aux | grep nm`
- Look for deadlocks in server logs
- Run with `--verbose` to see where it hangs

### Server Crashes During Tests

**Problem:** "⚠️ Servers crashed! Attempting restart..."

**Solutions:**
- Check server logs for segmentation faults
- Look for memory leaks or buffer overflows
- Run server manually and reproduce the failing command
- Use `valgrind` to detect memory issues:
  ```bash
  valgrind --leak-check=full ./nm 8080 9090
  ```

### Permission Denied Errors

**Problem:** Can't create/write files

**Solutions:**
```bash
# Fix storage directory permissions
chmod -R 755 storage_ss1 storage_ss2

# Fix executable permissions
chmod +x nm ss client_app
```

### Port Already in Use

**Problem:** Servers won't start due to port conflicts

**Solutions:**
```bash
# Kill existing processes
pkill -f './nm'
pkill -f './ss'

# Or kill specific port
lsof -ti :8080 | xargs kill -9
```

## Integration with CI/CD

### GitHub Actions Example

Create `.github/workflows/test.yml`:

```yaml
name: Docs++ Tests

on: [push, pull_request]

jobs:
  test:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v2
      - name: Build
        run: make
      - name: Run Tests
        run: python3 test_framework/test_runner.py
      - name: Upload Results
        uses: actions/upload-artifact@v2
        with:
          name: test-results
          path: test_results/
```

## Scoring Estimate

Based on test results, here's how it maps to project marks:

| Category | Tests | Marks | Weight |
|----------|-------|-------|--------|
| Basic File Operations | 5 | 40 | ~8 marks each |
| Write Operations | 3 | 30 | ~10 marks each |
| Advanced Operations | 6 | 90 | ~15 marks each |
| System Requirements | 3 | 40 | ~13 marks each |
| **Total** | **17** | **200** | |

**Estimated Score = (Passed Tests / Total Tests) × 200**

Example:
- 15/17 tests pass = ~176/200 marks = 88%
- 12/17 tests pass = ~141/200 marks = 70.5%

Note: Manual verification of some features (like persistence, actual concurrency) may affect final score.

## Contributing

To add more test cases:

1. Create new `TestCase` subclass
2. Implement `_execute()` method
3. Add to `TestSuite._initialize_tests()`
4. Run and verify

## Support

If you find issues with the test framework itself:

1. Check you're running Python 3.6+
2. Verify your code compiles: `make clean && make`
3. Try verbose mode: `--verbose`
4. Check test_results/ logs for details

## License

This test framework is provided for educational purposes as part of the OSN course project.
