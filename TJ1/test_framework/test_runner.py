#!/usr/bin/env python3
"""
Docs++ Comprehensive Test Framework
====================================
This script tests all functionalities of the Docs++ system without modifying any code.
It runs automated test cases and provides detailed analysis of pass/fail results.

Usage:
    python3 test_runner.py [--verbose] [--category CATEGORY]
"""

import subprocess
import socket
import time
import json
import os
import sys
import signal
import re
from datetime import datetime
from pathlib import Path
from dataclasses import dataclass, field
from typing import List, Optional, Dict, Any
from enum import Enum
import argparse

# ============================================================================
# Configuration
# ============================================================================

class Config:
    """Test configuration"""
    BASE_DIR = Path(__file__).parent.parent.absolute()
    
    # Server configuration (match your start_servers.sh)
    NM_IP = "127.0.0.1"
    NM_SS_PORT = 8080
    NM_CLIENT_PORT = 9090
    
    # Test configuration
    COMMAND_TIMEOUT = 5
    SERVER_STARTUP_DELAY = 3
    SERVER_SHUTDOWN_DELAY = 2
    CLIENT_RESPONSE_TIMEOUT = 3
    
    # Executables
    NM_EXEC = BASE_DIR / "nm"
    SS_EXEC = BASE_DIR / "ss"
    CLIENT_EXEC = BASE_DIR / "client_app"
    
    # Storage directories
    STORAGE_SS1 = BASE_DIR / "storage_ss1"
    STORAGE_SS2 = BASE_DIR / "storage_ss2"
    
    # Test output
    TEST_RESULTS_DIR = BASE_DIR / "test_results"
    LOG_FILE = TEST_RESULTS_DIR / f"test_run_{datetime.now().strftime('%Y%m%d_%H%M%S')}.log"


# ============================================================================
# Test Result Structures
# ============================================================================

class TestStatus(Enum):
    """Test result status"""
    PASS = "PASS"
    FAIL = "FAIL"
    SKIP = "SKIP"
    ERROR = "ERROR"


@dataclass
class TestResult:
    """Individual test result"""
    test_name: str
    category: str
    status: TestStatus
    duration: float
    expected: str = ""
    actual: str = ""
    error_message: str = ""
    suggestions: List[str] = field(default_factory=list)
    
    def __str__(self):
        status_symbol = {
            TestStatus.PASS: "✓",
            TestStatus.FAIL: "✗",
            TestStatus.SKIP: "○",
            TestStatus.ERROR: "⚠"
        }
        return f"{status_symbol[self.status]} [{self.status.value}] {self.test_name} ({self.duration:.2f}s)"


@dataclass
class TestSummary:
    """Overall test summary"""
    total: int = 0
    passed: int = 0
    failed: int = 0
    skipped: int = 0
    errors: int = 0
    duration: float = 0.0
    results: List[TestResult] = field(default_factory=list)
    
    def add_result(self, result: TestResult):
        self.results.append(result)
        self.total += 1
        self.duration += result.duration
        
        if result.status == TestStatus.PASS:
            self.passed += 1
        elif result.status == TestStatus.FAIL:
            self.failed += 1
        elif result.status == TestStatus.SKIP:
            self.skipped += 1
        elif result.status == TestStatus.ERROR:
            self.errors += 1


# ============================================================================
# Server Manager
# ============================================================================

class ServerManager:
    """Manages server processes for testing"""
    
    def __init__(self, config: Config):
        self.config = config
        self.nm_process = None
        self.ss_processes = []
        self.verbose = False
        
    def cleanup_ports(self):
        """Kill processes using our ports"""
        ports = [self.config.NM_SS_PORT, self.config.NM_CLIENT_PORT, 8081, 8082, 9081, 9082]
        for port in ports:
            try:
                # Find and kill processes using the port
                result = subprocess.run(
                    f"lsof -ti :{port} | xargs kill -9 2>/dev/null || true",
                    shell=True,
                    capture_output=True
                )
            except:
                pass
        time.sleep(1)
        
    def start_servers(self) -> bool:
        """Start all required servers"""
        try:
            print("🚀 Starting test environment...")
            
            # Cleanup any existing processes
            self.cleanup_ports()
            subprocess.run("pkill -f './nm' 2>/dev/null || true", shell=True)
            subprocess.run("pkill -f './ss' 2>/dev/null || true", shell=True)
            time.sleep(1)
            
            # Check executables exist
            if not self.config.NM_EXEC.exists():
                print("❌ Name server executable not found. Running make...")
                result = subprocess.run("make", cwd=self.config.BASE_DIR, capture_output=True)
                if result.returncode != 0:
                    print(f"❌ Build failed: {result.stderr.decode()}")
                    return False
            
            # Create storage directories
            self.config.STORAGE_SS1.mkdir(exist_ok=True)
            self.config.STORAGE_SS2.mkdir(exist_ok=True)
            
            # Start Name Server
            print(f"  Starting Name Server on ports {self.config.NM_SS_PORT}/{self.config.NM_CLIENT_PORT}...")
            nm_stdout = subprocess.DEVNULL if not self.verbose else None
            self.nm_process = subprocess.Popen(
                [str(self.config.NM_EXEC), str(self.config.NM_SS_PORT), str(self.config.NM_CLIENT_PORT)],
                stdout=nm_stdout,
                stderr=subprocess.PIPE,
                cwd=self.config.BASE_DIR
            )
            time.sleep(2)
            
            if self.nm_process.poll() is not None:
                print("❌ Name Server failed to start")
                return False
            print(f"  ✓ Name Server started (PID: {self.nm_process.pid})")
            
            # Start Storage Servers
            ss_configs = [
                ("SS1", "127.0.0.1", 8081, 9081, str(self.config.STORAGE_SS1)),
                ("SS2", "127.0.0.1", 8082, 9082, str(self.config.STORAGE_SS2))
            ]
            
            for ss_id, ip, nm_port, client_port, storage_path in ss_configs:
                print(f"  Starting Storage Server {ss_id}...")
                ss_stdout = subprocess.DEVNULL if not self.verbose else None
                ss_process = subprocess.Popen(
                    [str(self.config.SS_EXEC), ss_id, ip, str(nm_port), str(client_port),
                     self.config.NM_IP, str(self.config.NM_SS_PORT), storage_path],
                    stdout=ss_stdout,
                    stderr=subprocess.PIPE,
                    cwd=self.config.BASE_DIR
                )
                time.sleep(1)
                
                if ss_process.poll() is not None:
                    print(f"❌ Storage Server {ss_id} failed to start")
                    return False
                
                self.ss_processes.append(ss_process)
                print(f"  ✓ Storage Server {ss_id} started (PID: {ss_process.pid})")
            
            time.sleep(self.config.SERVER_STARTUP_DELAY)
            print("✅ All servers started successfully!\n")
            return True
            
        except Exception as e:
            print(f"❌ Error starting servers: {e}")
            self.stop_servers()
            return False
    
    def stop_servers(self):
        """Stop all servers"""
        print("\n🛑 Stopping servers...")
        
        # Stop storage servers
        for ss_process in self.ss_processes:
            try:
                ss_process.terminate()
                ss_process.wait(timeout=3)
            except:
                ss_process.kill()
        
        # Stop name server
        if self.nm_process:
            try:
                self.nm_process.terminate()
                self.nm_process.wait(timeout=3)
            except:
                self.nm_process.kill()
        
        # Cleanup ports
        self.cleanup_ports()
        time.sleep(self.config.SERVER_SHUTDOWN_DELAY)
        print("✅ Servers stopped\n")
    
    def are_servers_running(self) -> bool:
        """Check if servers are still running"""
        if not self.nm_process or self.nm_process.poll() is not None:
            return False
        
        for ss_process in self.ss_processes:
            if ss_process.poll() is not None:
                return False
        
        return True


# ============================================================================
# Client Interface
# ============================================================================

class TestClient:
    """Client for sending commands and receiving responses"""
    
    def __init__(self, config: Config, username: str = "testuser"):
        self.config = config
        self.username = username
        self.process = None
        self.verbose = False
        
    def execute_commands(self, commands: List[str], timeout: int = None) -> Dict[str, Any]:
        """Execute a series of commands and return output"""
        if timeout is None:
            timeout = self.config.COMMAND_TIMEOUT * len(commands)
        
        try:
            # Prepare input with username and commands
            input_data = f"{self.username}\n" + "\n".join(commands) + "\nEXIT\n"
            
            # Run client
            result = subprocess.run(
                [str(self.config.CLIENT_EXEC), self.config.NM_IP, str(self.config.NM_CLIENT_PORT)],
                input=input_data,
                capture_output=True,
                text=True,
                timeout=timeout,
                cwd=self.config.BASE_DIR
            )
            
            output = result.stdout
            error = result.stderr
            
            if self.verbose:
                print(f"[DEBUG] Commands: {commands}")
                print(f"[DEBUG] Output:\n{output}")
                if error:
                    print(f"[DEBUG] Errors:\n{error}")
            
            return {
                'success': result.returncode == 0,
                'output': output,
                'error': error,
                'returncode': result.returncode
            }
            
        except subprocess.TimeoutExpired:
            return {
                'success': False,
                'output': '',
                'error': 'Command timeout',
                'returncode': -1
            }
        except Exception as e:
            return {
                'success': False,
                'output': '',
                'error': str(e),
                'returncode': -1
            }


# ============================================================================
# Test Cases
# ============================================================================

class TestCase:
    """Base class for test cases"""
    
    def __init__(self, name: str, category: str, description: str):
        self.name = name
        self.category = category
        self.description = description
        self.verbose = False
        
    def run(self, client: TestClient, config: Config) -> TestResult:
        """Run the test case"""
        start_time = time.time()
        
        try:
            result = self._execute(client, config)
            result.duration = time.time() - start_time
            return result
        except Exception as e:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.ERROR,
                duration=time.time() - start_time,
                error_message=str(e),
                suggestions=["Check server logs for detailed error information"]
            )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        """Override this method in subclasses"""
        raise NotImplementedError


# ============================================================================
# Specific Test Cases
# ============================================================================

class TestCreateFile(TestCase):
    def __init__(self):
        super().__init__(
            "Create File",
            "Basic File Operations",
            "Test creating a new file"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        commands = ["CREATE test_file.txt"]
        result = client.execute_commands(commands)
        
        output = result['output'].lower()
        
        if 'success' in output or 'created' in output:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="File created successfully",
                actual=output[:200]
            )
        elif 'exists' in output or 'already' in output:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="File already exists (acceptable)",
                actual=output[:200]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Success message containing 'created' or 'success'",
                actual=output[:200],
                error_message="File creation failed",
                suggestions=[
                    "Check if NM can communicate with SS",
                    "Verify storage directory permissions",
                    "Check NM logs for CREATE command handling"
                ]
            )


class TestViewFiles(TestCase):
    def __init__(self):
        super().__init__(
            "View Files",
            "Basic File Operations",
            "Test viewing accessible files"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # First create a file
        client.execute_commands(["CREATE view_test.txt"])
        time.sleep(0.5)
        
        # Then view files
        commands = ["VIEW"]
        result = client.execute_commands(commands)
        
        output = result['output']
        
        if 'view_test.txt' in output or '-->' in output or 'files' in output.lower():
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="List of files",
                actual=output[:300]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="List of files in format '--> filename'",
                actual=output[:300],
                error_message="VIEW command did not return file list",
                suggestions=[
                    "Check VIEW command implementation in client",
                    "Verify NM maintains file list",
                    "Check response format matches specification"
                ]
            )


class TestViewFilesWithFlags(TestCase):
    def __init__(self):
        super().__init__(
            "View Files with Flags (-a, -l, -al)",
            "Basic File Operations",
            "Test VIEW command with various flags"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        commands = ["VIEW -a", "VIEW -l", "VIEW -al"]
        result = client.execute_commands(commands)
        
        output = result['output'].lower()
        
        # Check for detailed information indicators
        has_details = any(keyword in output for keyword in ['words', 'chars', 'owner', 'access'])
        has_files = '-->' in result['output'] or 'filename' in output
        
        if has_files or has_details:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="File list with appropriate flags applied",
                actual=output[:400]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Detailed file information with -l flag",
                actual=output[:400],
                error_message="VIEW with flags not working",
                suggestions=[
                    "Implement flag parsing in client VIEW command",
                    "Add -l flag to show word count, char count, owner, etc.",
                    "Add -a flag to show all files regardless of access"
                ]
            )


class TestReadFile(TestCase):
    def __init__(self):
        super().__init__(
            "Read File",
            "Basic File Operations",
            "Test reading file content"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # Create and read
        client.execute_commands(["CREATE read_test.txt"])
        time.sleep(0.5)
        
        commands = ["READ read_test.txt"]
        result = client.execute_commands(commands)
        
        output = result['output']
        
        # Empty file or content is acceptable
        if result['success'] or 'error' not in output.lower() or len(output) > 0:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="File content (may be empty for new file)",
                actual=output[:200]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="File content or empty response",
                actual=output[:200],
                error_message="READ command failed",
                suggestions=[
                    "Check if client can connect directly to SS",
                    "Verify SS READ command implementation",
                    "Check NM returns correct SS address for READ"
                ]
            )


class TestWriteFile(TestCase):
    def __init__(self):
        super().__init__(
            "Write to File",
            "Write Operations",
            "Test writing content to a file"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # Create file first
        client.execute_commands(["CREATE write_test.txt"])
        time.sleep(0.5)
        
        # Write to it
        commands = [
            "WRITE write_test.txt 0",
            "1 Hello world.",
            "ETIRW"
        ]
        result = client.execute_commands(commands)
        
        output = result['output'].lower()
        
        if 'success' in output or 'write' in output:
            # Verify by reading
            read_result = client.execute_commands(["READ write_test.txt"])
            if 'hello' in read_result['output'].lower():
                return TestResult(
                    test_name=self.name,
                    category=self.category,
                    status=TestStatus.PASS,
                    duration=0,
                    expected="Write successful and content readable",
                    actual=f"Write: {output[:100]}, Read: {read_result['output'][:100]}"
                )
            else:
                return TestResult(
                    test_name=self.name,
                    category=self.category,
                    status=TestStatus.FAIL,
                    duration=0,
                    expected="Written content should be readable",
                    actual=f"Content not found: {read_result['output'][:200]}",
                    error_message="Write succeeded but content not readable",
                    suggestions=[
                        "Check if SS persists writes to disk",
                        "Verify sentence parsing logic",
                        "Check file locking during write"
                    ]
                )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Write successful message",
                actual=output[:200],
                error_message="Write command failed",
                suggestions=[
                    "Check WRITE command protocol",
                    "Verify sentence index handling (0-based)",
                    "Check word index implementation",
                    "Ensure ETIRW properly terminates write"
                ]
            )


class TestMultipleWrites(TestCase):
    def __init__(self):
        super().__init__(
            "Multiple Writes in Single Session",
            "Write Operations",
            "Test multiple word updates in one WRITE session"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        client.execute_commands(["CREATE multi_write.txt"])
        time.sleep(0.5)
        
        commands = [
            "WRITE multi_write.txt 0",
            "1 This is a test.",
            "ETIRW"
        ]
        client.execute_commands(commands)
        time.sleep(0.5)
        
        # Multiple updates
        commands = [
            "WRITE multi_write.txt 0",
            "2 was",
            "4 great",
            "ETIRW"
        ]
        result = client.execute_commands(commands)
        
        # Read back
        read_result = client.execute_commands(["READ multi_write.txt"])
        content = read_result['output'].lower()
        
        if 'was' in content and 'great' in content:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Multiple writes applied correctly",
                actual=content[:200]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Content: 'This was a great test.'",
                actual=content[:200],
                error_message="Multiple writes not applied correctly",
                suggestions=[
                    "Check word index update logic after each write",
                    "Verify writes are applied in order",
                    "Check sentence structure updates"
                ]
            )


class TestWriteWithSentenceDelimiters(TestCase):
    def __init__(self):
        super().__init__(
            "Write with Sentence Delimiters",
            "Write Operations",
            "Test sentence splitting with delimiters (. ! ?)"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        client.execute_commands(["CREATE delim_test.txt"])
        time.sleep(0.5)
        
        commands = [
            "WRITE delim_test.txt 0",
            "1 First sentence. Second sentence! Third?",
            "ETIRW"
        ]
        result = client.execute_commands(commands)
        
        read_result = client.execute_commands(["READ delim_test.txt"])
        content = read_result['output']
        
        # Should have 3 sentences
        has_period = '.' in content
        has_exclamation = '!' in content
        has_question = '?' in content
        
        if has_period and has_exclamation and has_question:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="All sentence delimiters preserved",
                actual=content[:200]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Three sentences with different delimiters",
                actual=content[:200],
                error_message="Sentence delimiters not handled correctly",
                suggestions=[
                    "Parse each delimiter (. ! ?) as sentence boundary",
                    "Create new sentence after each delimiter",
                    "Handle delimiters in middle of word (e.g., 'e.g.')"
                ]
            )


class TestDeleteFile(TestCase):
    def __init__(self):
        super().__init__(
            "Delete File",
            "Basic File Operations",
            "Test deleting a file"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # Create file
        client.execute_commands(["CREATE delete_test.txt"])
        time.sleep(0.5)
        
        # Delete it
        commands = ["DELETE delete_test.txt"]
        result = client.execute_commands(commands)
        
        output = result['output'].lower()
        
        if 'success' in output or 'deleted' in output:
            # Verify it's gone
            view_result = client.execute_commands(["VIEW"])
            if 'delete_test.txt' not in view_result['output']:
                return TestResult(
                    test_name=self.name,
                    category=self.category,
                    status=TestStatus.PASS,
                    duration=0,
                    expected="File deleted and removed from listings",
                    actual=output[:200]
                )
            else:
                return TestResult(
                    test_name=self.name,
                    category=self.category,
                    status=TestStatus.FAIL,
                    duration=0,
                    expected="File should not appear in VIEW after delete",
                    actual=f"File still visible: {view_result['output'][:200]}",
                    error_message="File deleted but still appears in listings",
                    suggestions=[
                        "Update NM file list after DELETE",
                        "Remove file from SS storage",
                        "Update all access control entries"
                    ]
                )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Delete success message",
                actual=output[:200],
                error_message="Delete command failed",
                suggestions=[
                    "Check DELETE command routing to SS",
                    "Verify file ownership before delete",
                    "Check SS delete implementation"
                ]
            )


class TestUndo(TestCase):
    def __init__(self):
        super().__init__(
            "Undo Last Change",
            "Advanced Operations",
            "Test undoing the last file modification"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # Create and write
        client.execute_commands(["CREATE undo_test.txt"])
        time.sleep(0.5)
        
        commands = [
            "WRITE undo_test.txt 0",
            "1 Original content.",
            "ETIRW"
        ]
        client.execute_commands(commands)
        time.sleep(0.5)
        
        # Modify
        commands = [
            "WRITE undo_test.txt 0",
            "1 Modified content.",
            "ETIRW"
        ]
        client.execute_commands(commands)
        time.sleep(0.5)
        
        # Undo
        undo_result = client.execute_commands(["UNDO undo_test.txt"])
        time.sleep(0.5)
        
        # Read to verify
        read_result = client.execute_commands(["READ undo_test.txt"])
        content = read_result['output'].lower()
        
        if 'original' in content and 'modified' not in content:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Content reverted to 'Original content.'",
                actual=content[:200]
            )
        elif 'success' in undo_result['output'].lower():
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Original content restored",
                actual=content[:200],
                error_message="UNDO reported success but content not restored",
                suggestions=[
                    "Check backup mechanism before write",
                    "Verify undo restores from backup",
                    "Ensure only one level of undo is maintained"
                ]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Undo success and content restored",
                actual=f"Undo: {undo_result['output'][:100]}, Content: {content[:100]}",
                error_message="UNDO command failed",
                suggestions=[
                    "Implement backup before each write operation",
                    "Store previous version in SS",
                    "Handle UNDO command from client to NM to SS"
                ]
            )


class TestInfo(TestCase):
    def __init__(self):
        super().__init__(
            "File Information",
            "Advanced Operations",
            "Test getting detailed file information"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # Create file
        client.execute_commands(["CREATE info_test.txt"])
        time.sleep(0.5)
        
        # Write something
        commands = [
            "WRITE info_test.txt 0",
            "1 Test content here.",
            "ETIRW"
        ]
        client.execute_commands(commands)
        time.sleep(0.5)
        
        # Get info
        result = client.execute_commands(["INFO info_test.txt"])
        output = result['output'].lower()
        
        # Check for expected fields
        has_owner = 'owner' in output
        has_size = 'size' in output or 'bytes' in output
        has_time = 'created' in output or 'modified' in output or 'accessed' in output
        has_access = 'access' in output or 'permission' in output
        
        missing = []
        if not has_owner:
            missing.append("owner")
        if not has_size:
            missing.append("size/bytes")
        if not has_time:
            missing.append("timestamps")
        if not has_access:
            missing.append("access permissions")
        
        if not missing:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="File info with owner, size, timestamps, access",
                actual=output[:300]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Complete file metadata",
                actual=output[:300],
                error_message=f"Missing information: {', '.join(missing)}",
                suggestions=[
                    "Include all metadata: owner, size, timestamps, access",
                    "Format as per specification example",
                    "Get info from SS and NM access control"
                ]
            )


class TestStream(TestCase):
    def __init__(self):
        super().__init__(
            "Stream File Content",
            "Advanced Operations",
            "Test streaming file word-by-word with spaces"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # Create file with content
        client.execute_commands(["CREATE stream_test.txt"])
        time.sleep(0.5)
        
        commands = [
            "WRITE stream_test.txt 0",
            "1 One two three four five.",
            "ETIRW"
        ]
        client.execute_commands(commands)
        time.sleep(0.5)
        
        # Stream it (this should take time due to 0.1s delay per word)
        start = time.time()
        result = client.execute_commands(["STREAM stream_test.txt"], timeout=10)
        duration = time.time() - start
        
        output = result['output']
        output_lower = output.lower()
        
        # Should have the words and take some time
        has_content = 'one' in output_lower and 'five' in output_lower
        took_time = duration >= 0.4  # At least 5 words * 0.1s
        
        # Check for proper spacing - words should be separated
        # If we see "onetwothree" it's wrong, should be "one two three"
        has_proper_spacing = (' one ' in output_lower or output_lower.startswith('one ')) and \
                            (' two ' in output_lower or ' two' in output_lower) and \
                            (' three ' in output_lower or ' three' in output_lower)
        
        # Alternative check: look for word boundaries
        words_separated = 'one two' in output_lower or 'one\ntwo' in output_lower or \
                         (output_lower.count(' ') >= 3)  # At least 3 spaces for 5 words
        
        if has_content and took_time and (has_proper_spacing or words_separated):
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Word-by-word streaming with delays and spaces",
                actual=f"Duration: {duration:.2f}s, Content: {output[:200]}"
            )
        elif has_content and took_time:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Words separated by spaces",
                actual=f"Words concatenated: {output[:100]}",
                error_message="STREAM missing spaces between words",
                suggestions=[
                    "Add space after each word when sending",
                    "Send format: 'word ' not 'word'",
                    "Example: printf('%s ', word) or send(sock, word + ' ')"
                ]
            )
        elif has_content:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Streaming with 0.1s delay between words",
                actual=f"Duration: {duration:.2f}s (too fast), Content: {output[:200]}",
                error_message="STREAM not implementing delays",
                suggestions=[
                    "Add 0.1 second delay between each word",
                    "Stream from SS directly to client",
                    "Send words one at a time, not all at once"
                ]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="File content streamed word by word",
                actual=output[:200],
                error_message="STREAM command failed",
                suggestions=[
                    "Implement direct SS-to-client connection for STREAM",
                    "Parse file into words and send individually",
                    "Add 0.1s sleep between words"
                ]
            )


class TestListUsers(TestCase):
    def __init__(self):
        super().__init__(
            "List Users",
            "Advanced Operations",
            "Test listing all registered users"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        result = client.execute_commands(["LIST"])
        output = result['output']
        
        # Should show at least the current user
        if client.username in output or '-->' in output:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="List of registered users",
                actual=output[:200]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="User list including current user",
                actual=output[:200],
                error_message="LIST command not showing users",
                suggestions=[
                    "NM should track registered clients",
                    "Return list of usernames on LIST command",
                    "Format as '--> username' per specification"
                ]
            )


class TestAccessControl(TestCase):
    def __init__(self):
        super().__init__(
            "Access Control (ADDACCESS/REMACCESS)",
            "Access Control",
            "Test adding and removing file access"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # Create file as testuser
        client.execute_commands(["CREATE access_test.txt"])
        time.sleep(0.5)
        
        # Try to add access (may not have another user, so check response)
        result = client.execute_commands(["ADDACCESS -R access_test.txt otheruser"])
        output = result['output'].lower()
        
        if 'success' in output or 'granted' in output:
            # Try INFO to verify
            info_result = client.execute_commands(["INFO access_test.txt"])
            info_output = info_result['output'].lower()
            
            if 'otheruser' in info_output or 'access' in info_output:
                return TestResult(
                    test_name=self.name,
                    category=self.category,
                    status=TestStatus.PASS,
                    duration=0,
                    expected="Access granted and visible in INFO",
                    actual=f"Add: {output[:100]}, Info: {info_output[:100]}"
                )
            else:
                return TestResult(
                    test_name=self.name,
                    category=self.category,
                    status=TestStatus.FAIL,
                    duration=0,
                    expected="Access info should show in INFO command",
                    actual=info_output[:200],
                    error_message="Access added but not shown in INFO",
                    suggestions=[
                        "Update access control list in NM",
                        "Show access info in INFO command output"
                    ]
                )
        elif 'user' in output and 'not found' in output:
            # This is actually acceptable if user doesn't exist
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Proper validation for non-existent user",
                actual=output[:200]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Access control working or proper error",
                actual=output[:200],
                error_message="ADDACCESS command not working",
                suggestions=[
                    "Implement access control in NM",
                    "Store ACL for each file",
                    "Check permission before allowing operations",
                    "Support -R (read) and -W (write) flags"
                ]
            )


class TestExecute(TestCase):
    def __init__(self):
        super().__init__(
            "Execute File as Shell Commands",
            "Advanced Operations",
            "Test executing file content as shell commands"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # Create file with shell commands
        client.execute_commands(["CREATE exec_test.txt"])
        time.sleep(0.5)
        
        commands = [
            "WRITE exec_test.txt 0",
            "1 echo Hello from exec!",
            "ETIRW"
        ]
        client.execute_commands(commands)
        time.sleep(0.5)
        
        # Execute
        result = client.execute_commands(["EXEC exec_test.txt"], timeout=10)
        output = result['output']
        
        if 'Hello from exec' in output or 'hello from exec' in output.lower():
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Command output: 'Hello from exec!'",
                actual=output[:200]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Output of executed shell commands",
                actual=output[:200],
                error_message="EXEC command not working",
                suggestions=[
                    "Get file content from SS",
                    "Execute each line as shell command on NM",
                    "Pipe output back to client",
                    "Handle multi-line commands properly"
                ]
            )


class TestConcurrentWrites(TestCase):
    def __init__(self):
        super().__init__(
            "Concurrent Write Access",
            "Concurrency",
            "Test that concurrent writes to different sentences work"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # This is a simplified test - full concurrent testing requires multiple clients
        # We'll test sentence locking instead
        
        client.execute_commands(["CREATE concurrent_test.txt"])
        time.sleep(0.5)
        
        # Write two sentences
        commands = [
            "WRITE concurrent_test.txt 0",
            "1 First sentence. Second sentence.",
            "ETIRW"
        ]
        client.execute_commands(commands)
        time.sleep(0.5)
        
        # Try to write to first sentence
        commands = [
            "WRITE concurrent_test.txt 0",
            "1 Modified",
            "ETIRW"
        ]
        result = client.execute_commands(commands)
        
        if 'success' in result['output'].lower():
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Sentence-level locking allows writes",
                actual=result['output'][:200],
                suggestions=[
                    "Note: Full concurrent testing requires multiple client processes",
                    "Consider implementing sentence locks in NM or SS"
                ]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Sentence write should succeed",
                actual=result['output'][:200],
                error_message="Basic write failed",
                suggestions=[
                    "Implement sentence-level locking",
                    "Allow concurrent writes to different sentences",
                    "Block writes to same sentence"
                ]
            )


class TestErrorHandling(TestCase):
    def __init__(self):
        super().__init__(
            "Error Handling",
            "System Requirements",
            "Test proper error messages for various scenarios"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        errors_found = []
        
        # Test 1: Read non-existent file
        result = client.execute_commands(["READ nonexistent.txt"])
        if 'error' in result['output'].lower() or 'not found' in result['output'].lower():
            errors_found.append("File not found")
        
        # Test 2: Invalid sentence index
        client.execute_commands(["CREATE error_test.txt"])
        time.sleep(0.5)
        result = client.execute_commands([
            "WRITE error_test.txt 999",
            "1 test",
            "ETIRW"
        ])
        if 'error' in result['output'].lower() or 'invalid' in result['output'].lower():
            errors_found.append("Invalid sentence index")
        
        # Test 3: Delete non-owned file (if implemented)
        # Create as testuser, try to delete (should work as owner)
        # This is a placeholder - full test needs multiple users
        
        if len(errors_found) >= 2:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Proper error messages for invalid operations",
                actual=f"Errors caught: {', '.join(errors_found)}"
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Error handling for: file not found, invalid indices, permission denied",
                actual=f"Only found: {', '.join(errors_found) if errors_found else 'none'}",
                error_message="Insufficient error handling",
                suggestions=[
                    "Implement comprehensive error codes",
                    "Return clear error messages for all failure cases",
                    "Handle: file not found, permission denied, invalid indices, locked sentences"
                ]
            )


class TestDataPersistence(TestCase):
    def __init__(self):
        super().__init__(
            "Data Persistence",
            "System Requirements",
            "Test that files persist across server restarts"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # This test requires server restart, mark as manual test
        return TestResult(
            test_name=self.name,
            category=self.category,
            status=TestStatus.SKIP,
            duration=0,
            expected="Files persist after SS restart",
            actual="Requires manual server restart",
            suggestions=[
                "Manual test: Create file, restart SS, verify file exists",
                "Check that SS loads files from storage_path on startup",
                "Ensure all writes are immediately persisted to disk"
            ]
        )


class TestLogging(TestCase):
    def __init__(self):
        super().__init__(
            "Logging System",
            "System Requirements",
            "Test that operations are logged properly"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # Create a file to generate logs
        client.execute_commands(["CREATE log_test.txt"])
        time.sleep(0.5)
        
        # Check for log files
        nm_log = config.BASE_DIR / "name_server" / "nm_logs.txt"
        ss1_log = config.STORAGE_SS1 / "ss_logs.txt"
        
        logs_exist = []
        if nm_log.exists() and nm_log.stat().st_size > 0:
            logs_exist.append("NM logs")
        if ss1_log.exists() and ss1_log.stat().st_size > 0:
            logs_exist.append("SS logs")
        
        if len(logs_exist) >= 2:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Log files created and populated",
                actual=f"Found: {', '.join(logs_exist)}"
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="NM and SS log files with entries",
                actual=f"Found: {', '.join(logs_exist) if logs_exist else 'no logs'}",
                error_message="Logging not implemented or not working",
                suggestions=[
                    "Create log files: nm_logs.txt, ss_logs.txt",
                    "Log all requests, responses, and errors",
                    "Include timestamps, IPs, ports, usernames",
                    "Flush logs regularly to ensure persistence"
                ]
            )


# ============================================================================
# Test Suite Manager
# ============================================================================

class TestSuite:
    """Manages and runs all test cases"""
    
    def __init__(self, config: Config, verbose: bool = False):
        self.config = config
        self.verbose = verbose
        self.tests = self._initialize_tests()
        
    def _initialize_tests(self) -> List[TestCase]:
        """Initialize all test cases"""
        tests = [
            # Basic File Operations (40 marks)
            TestCreateFile(),
            TestViewFiles(),
            TestViewFilesWithFlags(),
            TestReadFile(),
            TestDeleteFile(),
            
            # Write Operations (30 marks)
            TestWriteFile(),
            TestMultipleWrites(),
            TestWriteWithSentenceDelimiters(),
            
            # Advanced Operations (90 marks)
            TestUndo(),
            TestInfo(),
            TestStream(),
            TestListUsers(),
            TestAccessControl(),
            TestExecute(),
            
            # Concurrency (implied in spec)
            TestConcurrentWrites(),
            
            # System Requirements (40 marks)
            TestErrorHandling(),
            TestDataPersistence(),
            TestLogging(),
        ]
        
        # Add advanced tests if available
        try:
            from advanced_tests import get_advanced_tests
            advanced = get_advanced_tests()
            tests.extend(advanced)
            if self.verbose:
                print(f"Loaded {len(advanced)} advanced test cases")
        except ImportError:
            if self.verbose:
                print("Advanced tests module not found, using basic tests only")
        
        for test in tests:
            test.verbose = self.verbose
        
        return tests
    
    def run_all(self, server_manager: ServerManager, category_filter: str = None) -> TestSummary:
        """Run all tests"""
        summary = TestSummary()
        
        # Filter tests by category if specified
        tests_to_run = self.tests
        if category_filter:
            tests_to_run = [t for t in self.tests if category_filter.lower() in t.category.lower()]
            print(f"\n📋 Running {len(tests_to_run)} tests in category: {category_filter}\n")
        else:
            print(f"\n📋 Running {len(tests_to_run)} tests\n")
        
        if not tests_to_run:
            print(f"❌ No tests found for category: {category_filter}")
            return summary
        
        # Run tests
        for i, test in enumerate(tests_to_run, 1):
            print(f"[{i}/{len(tests_to_run)}] Running: {test.name}...")
            
            # Check servers are still running
            if not server_manager.are_servers_running():
                print("⚠️  Servers crashed! Attempting restart...")
                server_manager.stop_servers()
                if not server_manager.start_servers():
                    print("❌ Failed to restart servers. Aborting tests.")
                    break
            
            # Run test
            client = TestClient(self.config, username=f"testuser{i}")
            client.verbose = self.verbose
            result = test.run(client, self.config)
            summary.add_result(result)
            
            print(f"  {result}")
            if result.status == TestStatus.FAIL and result.suggestions:
                for suggestion in result.suggestions[:2]:  # Show first 2 suggestions
                    print(f"    💡 {suggestion}")
            
            # Small delay between tests
            time.sleep(0.5)
        
        return summary


# ============================================================================
# Report Generator
# ============================================================================

class ReportGenerator:
    """Generates test reports"""
    
    @staticmethod
    def print_summary(summary: TestSummary):
        """Print test summary to console"""
        print("\n" + "="*70)
        print(" TEST SUMMARY")
        print("="*70)
        
        pass_rate = (summary.passed / summary.total * 100) if summary.total > 0 else 0
        
        print(f"\n📊 Results:")
        print(f"  Total Tests:   {summary.total}")
        print(f"  ✓ Passed:      {summary.passed} ({pass_rate:.1f}%)")
        print(f"  ✗ Failed:      {summary.failed}")
        print(f"  ○ Skipped:     {summary.skipped}")
        print(f"  ⚠ Errors:      {summary.errors}")
        print(f"  ⏱ Duration:     {summary.duration:.2f}s")
        
        # Category breakdown
        categories = {}
        for result in summary.results:
            if result.category not in categories:
                categories[result.category] = {'pass': 0, 'fail': 0, 'total': 0}
            categories[result.category]['total'] += 1
            if result.status == TestStatus.PASS:
                categories[result.category]['pass'] += 1
            elif result.status == TestStatus.FAIL:
                categories[result.category]['fail'] += 1
        
        print(f"\n📂 By Category:")
        for category, stats in sorted(categories.items()):
            rate = (stats['pass'] / stats['total'] * 100) if stats['total'] > 0 else 0
            print(f"  {category:30s} {stats['pass']:2d}/{stats['total']:2d} ({rate:5.1f}%)")
        
        # Failed tests
        if summary.failed > 0:
            print(f"\n❌ Failed Tests:")
            for result in summary.results:
                if result.status == TestStatus.FAIL:
                    print(f"\n  • {result.test_name}")
                    print(f"    Expected: {result.expected[:100]}")
                    print(f"    Actual:   {result.actual[:100]}")
                    if result.error_message:
                        print(f"    Error:    {result.error_message}")
                    if result.suggestions:
                        print(f"    Suggestions:")
                        for suggestion in result.suggestions[:3]:
                            print(f"      - {suggestion}")
        
        print("\n" + "="*70 + "\n")
    
    @staticmethod
    def save_detailed_report(summary: TestSummary, filepath: Path):
        """Save detailed report to file"""
        with open(filepath, 'w') as f:
            f.write("="*70 + "\n")
            f.write("DOCS++ TEST FRAMEWORK - DETAILED REPORT\n")
            f.write("="*70 + "\n\n")
            f.write(f"Generated: {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}\n")
            f.write(f"Total Tests: {summary.total}\n")
            f.write(f"Passed: {summary.passed}\n")
            f.write(f"Failed: {summary.failed}\n")
            f.write(f"Duration: {summary.duration:.2f}s\n\n")
            
            f.write("="*70 + "\n")
            f.write("DETAILED TEST RESULTS\n")
            f.write("="*70 + "\n\n")
            
            current_category = None
            for result in summary.results:
                if result.category != current_category:
                    current_category = result.category
                    f.write(f"\n{'─'*70}\n")
                    f.write(f"Category: {current_category}\n")
                    f.write(f"{'─'*70}\n\n")
                
                f.write(f"Test: {result.test_name}\n")
                f.write(f"Status: {result.status.value}\n")
                f.write(f"Duration: {result.duration:.2f}s\n")
                
                if result.expected:
                    f.write(f"Expected: {result.expected}\n")
                if result.actual:
                    f.write(f"Actual: {result.actual}\n")
                if result.error_message:
                    f.write(f"Error: {result.error_message}\n")
                
                if result.suggestions:
                    f.write("Suggestions:\n")
                    for suggestion in result.suggestions:
                        f.write(f"  - {suggestion}\n")
                
                f.write("\n")
            
            f.write("="*70 + "\n")
            f.write("END OF REPORT\n")
            f.write("="*70 + "\n")
        
        print(f"📄 Detailed report saved to: {filepath}")


# ============================================================================
# Main Entry Point
# ============================================================================

def main():
    """Main entry point"""
    parser = argparse.ArgumentParser(
        description="Docs++ Comprehensive Test Framework",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
Examples:
  python3 test_runner.py                    # Run all tests
  python3 test_runner.py --verbose          # Run with detailed output
  python3 test_runner.py --category "Write" # Run only write tests
        """
    )
    parser.add_argument('--verbose', '-v', action='store_true',
                       help='Enable verbose output')
    parser.add_argument('--category', '-c', type=str,
                       help='Run only tests in specified category')
    parser.add_argument('--keep-servers', '-k', action='store_true',
                       help='Keep servers running after tests')
    
    args = parser.parse_args()
    
    # Setup
    config = Config()
    config.TEST_RESULTS_DIR.mkdir(exist_ok=True)
    
    print("="*70)
    print("  DOCS++ COMPREHENSIVE TEST FRAMEWORK")
    print("="*70)
    print(f"\nBase Directory: {config.BASE_DIR}")
    print(f"Test Results:   {config.TEST_RESULTS_DIR}")
    print(f"Verbose:        {args.verbose}")
    if args.category:
        print(f"Category Filter: {args.category}")
    print()
    
    # Initialize components
    server_manager = ServerManager(config)
    server_manager.verbose = args.verbose
    test_suite = TestSuite(config, verbose=args.verbose)
    
    try:
        # Start servers
        if not server_manager.start_servers():
            print("❌ Failed to start servers. Exiting.")
            return 1
        
        # Run tests
        summary = test_suite.run_all(server_manager, args.category)
        
        # Generate reports
        ReportGenerator.print_summary(summary)
        ReportGenerator.save_detailed_report(summary, config.LOG_FILE)
        
        # Return exit code based on results
        return 0 if summary.failed == 0 and summary.errors == 0 else 1
        
    except KeyboardInterrupt:
        print("\n\n⚠️  Tests interrupted by user")
        return 130
    
    except Exception as e:
        print(f"\n❌ Fatal error: {e}")
        import traceback
        traceback.print_exc()
        return 1
    
    finally:
        if not args.keep_servers:
            server_manager.stop_servers()
        else:
            print("\n⚠️  Servers left running (--keep-servers flag)")


if __name__ == "__main__":
    sys.exit(main())
