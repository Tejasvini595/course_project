"""
Docs++ Test Framework Configuration
Edit this file to customize test behavior
"""

# ============================================================================
# Server Configuration
# ============================================================================

# Name Server
NM_IP = "127.0.0.1"
NM_SS_PORT = 8080         # Port for SS connections
NM_CLIENT_PORT = 9090     # Port for client connections

# Storage Servers
STORAGE_SERVERS = [
    {
        "id": "SS1",
        "ip": "127.0.0.1",
        "nm_port": 8081,
        "client_port": 9081,
        "storage_path": "./storage_ss1"
    },
    {
        "id": "SS2",
        "ip": "127.0.0.1",
        "nm_port": 8082,
        "client_port": 9082,
        "storage_path": "./storage_ss2"
    }
]

# ============================================================================
# Test Timing Configuration
# ============================================================================

# How long to wait for a single command to complete (seconds)
COMMAND_TIMEOUT = 5

# How long to wait after starting servers before running tests (seconds)
SERVER_STARTUP_DELAY = 3

# How long to wait after stopping servers (seconds)
SERVER_SHUTDOWN_DELAY = 2

# How long to wait for client response (seconds)
CLIENT_RESPONSE_TIMEOUT = 3

# Delay between tests (seconds)
INTER_TEST_DELAY = 0.5

# ============================================================================
# Test Selection
# ============================================================================

# Set to True to enable verbose output (shows all commands and responses)
VERBOSE_MODE = False

# Set to False to skip specific test categories
ENABLE_BASIC_TESTS = True
ENABLE_WRITE_TESTS = True
ENABLE_ADVANCED_TESTS = True
ENABLE_CONCURRENCY_TESTS = True
ENABLE_SYSTEM_TESTS = True

# ============================================================================
# Test Users
# ============================================================================

# Test usernames to use
TEST_USERS = [
    "testuser1",
    "testuser2",
    "testuser3"
]

# ============================================================================
# File Paths
# ============================================================================

# Executables (relative to project root)
NM_EXECUTABLE = "nm"
SS_EXECUTABLE = "ss"
CLIENT_EXECUTABLE = "client_app"

# ============================================================================
# Report Configuration
# ============================================================================

# Save detailed test reports
SAVE_DETAILED_REPORTS = True

# Report directory (relative to project root)
REPORT_DIRECTORY = "test_results"

# Include suggestions in report
INCLUDE_SUGGESTIONS = True

# Maximum number of suggestions to show per failure
MAX_SUGGESTIONS = 3

# ============================================================================
# Advanced Options
# ============================================================================

# Automatically restart servers if they crash during tests
AUTO_RESTART_SERVERS = True

# Maximum number of restart attempts
MAX_RESTART_ATTEMPTS = 3

# Stop all tests if a server crash is detected
STOP_ON_SERVER_CRASH = False

# Clean storage directories before tests
CLEAN_STORAGE_BEFORE_TESTS = False

# ============================================================================
# Scoring Configuration
# ============================================================================

# Marks per category (for estimation)
MARKS_BASIC = 40
MARKS_WRITE = 30
MARKS_ADVANCED = 90
MARKS_CONCURRENCY = 10
MARKS_SYSTEM = 40
TOTAL_MARKS = 200

# ============================================================================
# Debug Options
# ============================================================================

# Keep servers running after tests (for manual debugging)
KEEP_SERVERS_AFTER_TESTS = False

# Print server stdout/stderr
SHOW_SERVER_OUTPUT = False

# Save server logs to test results
SAVE_SERVER_LOGS = True

# ============================================================================
# Test-Specific Configuration
# ============================================================================

# Stream test - words to expect in output
STREAM_TEST_DELAY = 0.1  # Seconds between words

# Write test - maximum words per sentence
MAX_WORDS_PER_SENTENCE = 100

# Concurrent test - maximum sentence locks
MAX_SENTENCE_LOCKS = 10

# ============================================================================
# Notes
# ============================================================================

"""
To use this configuration:

1. Import in test_runner.py:
   from test_config import *

2. Update Config class:
   class Config:
       NM_IP = NM_IP
       NM_CLIENT_PORT = NM_CLIENT_PORT
       COMMAND_TIMEOUT = COMMAND_TIMEOUT
       # etc.

3. Or directly modify values above

Common adjustments:
- Increase timeouts if tests timeout frequently
- Change ports if conflicts occur
- Add more test users for concurrent testing
- Enable verbose mode for debugging
- Disable test categories to focus on specific features
"""
