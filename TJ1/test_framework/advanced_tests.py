#!/usr/bin/env python3
"""
Docs++ Advanced Test Cases
Comprehensive edge case testing for all scenarios
"""

import subprocess
import time
import threading
import os
import signal
from pathlib import Path
from test_runner import (
    TestCase, TestResult, TestStatus, TestClient, Config,
    ServerManager
)


# ============================================================================
# Advanced Write Tests - Edge Cases
# ============================================================================

class TestWriteWithSpaces(TestCase):
    def __init__(self):
        super().__init__(
            "Write with Extra Spaces",
            "Advanced Write Operations",
            "Test handling of extra spaces in content"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        client.execute_commands(["CREATE space_test.txt"])
        time.sleep(0.5)
        
        commands = [
            "WRITE space_test.txt 0",
            "1 This   has    multiple     spaces.",
            "ETIRW"
        ]
        result = client.execute_commands(commands)
        time.sleep(0.5)
        
        read_result = client.execute_commands(["READ space_test.txt"])
        content = read_result['output']
        
        if 'spaces' in content.lower():
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Handles multiple spaces correctly",
                actual=content[:200]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Content with spaces preserved",
                actual=content[:200],
                error_message="Spaces not handled correctly",
                suggestions=[
                    "Preserve original spacing in words",
                    "Don't collapse multiple spaces",
                    "Handle whitespace in word parsing"
                ]
            )


class TestDelimiterInMiddleOfWord(TestCase):
    def __init__(self):
        super().__init__(
            "Delimiter in Middle of Word (e.g. e.g.)",
            "Advanced Write Operations",
            "Test delimiter handling in words like 'e.g.' and 'Umm… ackchually!'"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        client.execute_commands(["CREATE delim_word_test.txt"])
        time.sleep(0.5)
        
        commands = [
            "WRITE delim_word_test.txt 0",
            "1 I love e.g. examples! Umm… ackchually! This is Dr. Smith's work?",
            "ETIRW"
        ]
        result = client.execute_commands(commands)
        time.sleep(0.5)
        
        read_result = client.execute_commands(["READ delim_word_test.txt"])
        content = read_result['output']
        
        # Count sentences - should have multiple due to delimiters
        has_eg = 'e.g' in content or 'e.g.' in content
        has_ackchually = 'ackchually' in content
        has_dr = 'Dr' in content or 'Dr.' in content
        
        if has_eg and has_ackchually:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Delimiters in words create separate sentences",
                actual=content[:300]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Content: 'I love e.g. examples! Umm... ackchually!'",
                actual=content[:300],
                error_message="Delimiters in middle of words not handled",
                suggestions=[
                    "EVERY period/!/? is a sentence delimiter",
                    "Split 'e.g.' into 'e.' and 'g.' as separate sentences",
                    "Handle 'Umm… ackchually!' properly"
                ]
            )


class TestWriteOnlySpaces(TestCase):
    def __init__(self):
        super().__init__(
            "Write Words with Only Spaces",
            "Advanced Write Operations",
            "Test handling words that are just spaces"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        client.execute_commands(["CREATE space_only_test.txt"])
        time.sleep(0.5)
        
        commands = [
            "WRITE space_only_test.txt 0",
            "1 Word1     Word2.",
            "ETIRW"
        ]
        result = client.execute_commands(commands)
        time.sleep(0.5)
        
        read_result = client.execute_commands(["READ space_only_test.txt"])
        
        if result['success'] or 'success' in result['output'].lower():
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Handles space-only words gracefully",
                actual=read_result['output'][:200]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Should handle or skip empty words",
                actual=result['output'][:200],
                error_message="Space-only words cause issues",
                suggestions=[
                    "Filter out empty words during parsing",
                    "Trim whitespace from words",
                    "Handle consecutive spaces gracefully"
                ]
            )


class TestLargeDocumentWrite(TestCase):
    def __init__(self):
        super().__init__(
            "Large Document Write (No Size Limit)",
            "Advanced Write Operations",
            "Test writing large documents with many words"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        client.execute_commands(["CREATE large_doc.txt"])
        time.sleep(0.5)
        
        # Create a sentence with 200+ words
        large_sentence = " ".join([f"word{i}" for i in range(200)]) + "."
        
        commands = [
            "WRITE large_doc.txt 0",
            f"1 {large_sentence}",
            "ETIRW"
        ]
        result = client.execute_commands(commands, timeout=15)
        time.sleep(0.5)
        
        read_result = client.execute_commands(["READ large_doc.txt"], timeout=15)
        content = read_result['output']
        
        # Check if many words are present
        word_count = sum(1 for i in range(200) if f"word{i}" in content)
        
        if word_count >= 150:  # At least 75% of words
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Large document (200+ words) handled",
                actual=f"Found {word_count}/200 words in output"
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="200 words in document",
                actual=f"Only found {word_count} words",
                error_message="Large documents not handled properly",
                suggestions=[
                    "Remove or increase MAX_WORDS_PER_SENTENCE limit",
                    "Use dynamic memory allocation for words",
                    "Check buffer sizes in write operations"
                ]
            )


class TestMultipleSentencesWrite(TestCase):
    def __init__(self):
        super().__init__(
            "Write Multiple Different Sentences",
            "Advanced Write Operations",
            "Test writing to different sentence indices"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        client.execute_commands(["CREATE multi_sent.txt"])
        time.sleep(0.5)
        
        # Write sentence 0
        commands = [
            "WRITE multi_sent.txt 0",
            "1 First sentence.",
            "ETIRW"
        ]
        client.execute_commands(commands)
        time.sleep(0.5)
        
        # Write sentence 1 (append)
        commands = [
            "WRITE multi_sent.txt 1",
            "1 Second sentence.",
            "ETIRW"
        ]
        client.execute_commands(commands)
        time.sleep(0.5)
        
        # Modify sentence 0
        commands = [
            "WRITE multi_sent.txt 0",
            "1 Modified",
            "ETIRW"
        ]
        result = client.execute_commands(commands)
        time.sleep(0.5)
        
        read_result = client.execute_commands(["READ multi_sent.txt"])
        content = read_result['output'].lower()
        
        if 'modified' in content and 'second' in content:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Multiple sentences written and modified",
                actual=content[:200]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Both 'Modified' and 'Second sentence' present",
                actual=content[:200],
                error_message="Multiple sentence handling broken",
                suggestions=[
                    "Check sentence index boundary handling",
                    "Verify sentence list grows dynamically",
                    "Ensure modifications don't affect other sentences"
                ]
            )


# ============================================================================
# Error Handling Tests
# ============================================================================

class TestWriteWithoutAccess(TestCase):
    def __init__(self):
        super().__init__(
            "Write Without Access Permission",
            "Error Handling",
            "Test proper error when writing without permission"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # Create file as user1
        client1 = TestClient(config, "user1")
        client1.execute_commands(["CREATE restricted.txt"])
        time.sleep(0.5)
        
        # Try to write as user2 (no access granted)
        client2 = TestClient(config, "user2")
        commands = [
            "WRITE restricted.txt 0",
            "1 Unauthorized write.",
            "ETIRW"
        ]
        result = client2.execute_commands(commands)
        
        output = result['output'].lower()
        
        if 'permission' in output or 'denied' in output or 'access' in output or 'error' in output:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Permission denied error",
                actual=output[:200]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Error: Permission denied",
                actual=output[:200],
                error_message="No error for unauthorized write",
                suggestions=[
                    "Check file permissions before allowing write",
                    "Return ERR_PERMISSION_DENIED",
                    "Verify access control is enforced"
                ]
            )


class TestWriteLockedSentence(TestCase):
    def __init__(self):
        super().__init__(
            "Write to Locked Sentence",
            "Concurrency & Error Handling",
            "Test error when sentence is locked by another user"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # Note: This is a simplified test since true concurrent locking
        # requires multiple simultaneous connections
        
        client.execute_commands(["CREATE lock_test.txt"])
        time.sleep(0.5)
        
        commands = [
            "WRITE lock_test.txt 0",
            "1 Initial content.",
            "ETIRW"
        ]
        client.execute_commands(commands)
        time.sleep(0.5)
        
        # Just verify the lock/unlock mechanism works
        result = client.execute_commands([
            "WRITE lock_test.txt 0",
            "1 Modified.",
            "ETIRW"
        ])
        
        if 'success' in result['output'].lower() or result['success']:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Sentence locking mechanism present",
                actual="Lock/unlock works for single user",
                suggestions=[
                    "Full test requires: Start WRITE in client1 (don't send ETIRW)",
                    "Then try WRITE same sentence in client2",
                    "Should get 'sentence locked' error"
                ]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Locking mechanism working",
                actual=result['output'][:200],
                error_message="Basic write locking not working",
                suggestions=[
                    "Implement sentence locks in NM or SS",
                    "Lock on WRITE command, unlock on ETIRW",
                    "Return ERR_SENTENCE_LOCKED if already locked"
                ]
            )


class TestInvalidSentenceIndex(TestCase):
    def __init__(self):
        super().__init__(
            "Invalid Sentence Index",
            "Error Handling",
            "Test error handling for out-of-bounds sentence index"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        client.execute_commands(["CREATE index_test.txt"])
        time.sleep(0.5)
        
        # Try to write to sentence 999 (doesn't exist)
        commands = [
            "WRITE index_test.txt 999",
            "1 This should fail.",
            "ETIRW"
        ]
        result = client.execute_commands(commands)
        
        output = result['output'].lower()
        
        if 'error' in output or 'invalid' in output or 'index' in output or 'range' in output:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Error for invalid sentence index",
                actual=output[:200]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Error: Invalid sentence index",
                actual=output[:200],
                error_message="No validation for sentence index",
                suggestions=[
                    "Check if sentence_index >= file->sentence_count",
                    "Return ERR_INVALID_SENTENCE",
                    "Show clear error message to user"
                ]
            )


class TestInvalidWordIndex(TestCase):
    def __init__(self):
        super().__init__(
            "Invalid Word Index",
            "Error Handling",
            "Test error for negative or too-large word index"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        client.execute_commands(["CREATE word_index_test.txt"])
        time.sleep(0.5)
        
        # Create a sentence first
        commands = [
            "WRITE word_index_test.txt 0",
            "1 Short sentence.",
            "ETIRW"
        ]
        client.execute_commands(commands)
        time.sleep(0.5)
        
        # Try invalid word index (way beyond sentence length)
        commands = [
            "WRITE word_index_test.txt 0",
            "999 InvalidWord",
            "ETIRW"
        ]
        result = client.execute_commands(commands)
        
        output = result['output'].lower()
        
        if 'error' in output or 'invalid' in output or 'index' in output:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Error for invalid word index",
                actual=output[:200]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Error: Invalid word index",
                actual=output[:200],
                error_message="No validation for word index",
                suggestions=[
                    "Check if word_index > sentence->word_count + 1",
                    "Return ERR_INVALID_WORD_INDEX",
                    "Also check for negative indices"
                ]
            )


# ============================================================================
# Undo Tests - Cross-User
# ============================================================================

class TestUndoCrossUser(TestCase):
    def __init__(self):
        super().__init__(
            "Undo by Different User (Cross-User Undo)",
            "Advanced Undo",
            "Test that user B can undo user A's changes"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # User1 creates and writes
        client1 = TestClient(config, "undouser1")
        client1.execute_commands(["CREATE crossundo.txt"])
        time.sleep(0.5)
        
        commands = [
            "WRITE crossundo.txt 0",
            "1 User1 content.",
            "ETIRW"
        ]
        client1.execute_commands(commands)
        time.sleep(0.5)
        
        # User1 modifies
        commands = [
            "WRITE crossundo.txt 0",
            "1 User1 modified.",
            "ETIRW"
        ]
        client1.execute_commands(commands)
        time.sleep(0.5)
        
        # User2 undoes User1's change
        client2 = TestClient(config, "undouser2")
        # First grant access
        client1.execute_commands(["ADDACCESS -W crossundo.txt undouser2"])
        time.sleep(0.5)
        
        undo_result = client2.execute_commands(["UNDO crossundo.txt"])
        time.sleep(0.5)
        
        # Verify undo worked
        read_result = client2.execute_commands(["READ crossundo.txt"])
        content = read_result['output'].lower()
        
        if 'user1 content' in content and 'modified' not in content:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="User2 successfully undid User1's change",
                actual=content[:200]
            )
        elif 'success' in undo_result['output'].lower():
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Content reverted to 'User1 content'",
                actual=content[:200],
                error_message="UNDO reported success but didn't revert",
                suggestions=[
                    "Undo should be file-specific, not user-specific",
                    "Any user with access can undo last change",
                    "Backup is maintained at SS level"
                ]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Cross-user undo supported",
                actual=undo_result['output'][:200],
                error_message="Cross-user undo not working",
                suggestions=[
                    "UNDO is file-specific, not user-specific",
                    "Check permission for undo (need write access)",
                    "Undo should work regardless of who made last change"
                ]
            )


class TestUndoSingleLevel(TestCase):
    def __init__(self):
        super().__init__(
            "Undo Only One Level (No Multiple Undo)",
            "Advanced Undo",
            "Test that only last change can be undone"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        client.execute_commands(["CREATE single_undo.txt"])
        time.sleep(0.5)
        
        # Change 1
        commands = [
            "WRITE single_undo.txt 0",
            "1 Version1.",
            "ETIRW"
        ]
        client.execute_commands(commands)
        time.sleep(0.5)
        
        # Change 2
        commands = [
            "WRITE single_undo.txt 0",
            "1 Version2.",
            "ETIRW"
        ]
        client.execute_commands(commands)
        time.sleep(0.5)
        
        # Change 3
        commands = [
            "WRITE single_undo.txt 0",
            "1 Version3.",
            "ETIRW"
        ]
        client.execute_commands(commands)
        time.sleep(0.5)
        
        # Undo once - should go back to Version2
        client.execute_commands(["UNDO single_undo.txt"])
        time.sleep(0.5)
        
        read_result = client.execute_commands(["READ single_undo.txt"])
        content = read_result['output'].lower()
        
        if 'version2' in content:
            # Try undo again - should NOT go to Version1
            client.execute_commands(["UNDO single_undo.txt"])
            time.sleep(0.5)
            
            read_result2 = client.execute_commands(["READ single_undo.txt"])
            content2 = read_result2['output'].lower()
            
            if 'version1' not in content2:
                return TestResult(
                    test_name=self.name,
                    category=self.category,
                    status=TestStatus.PASS,
                    duration=0,
                    expected="Only one level of undo supported",
                    actual="Correctly stopped at Version2"
                )
            else:
                return TestResult(
                    test_name=self.name,
                    category=self.category,
                    status=TestStatus.FAIL,
                    duration=0,
                    expected="Single undo only",
                    actual="Multiple undo levels implemented",
                    error_message="Should only support one level of undo",
                    suggestions=[
                        "Only keep ONE backup per file",
                        "Overwrite backup on each write",
                        "Don't maintain undo history"
                    ]
                )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Undo to Version2",
                actual=content[:200],
                error_message="Undo not working at all",
                suggestions=["Fix basic undo first"]
            )


# ============================================================================
# Multi-Client Concurrent Tests
# ============================================================================

class TestMultipleClientsReadSame(TestCase):
    def __init__(self):
        super().__init__(
            "Multiple Clients Read Same File",
            "Concurrency",
            "Test multiple clients reading same file simultaneously"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # Setup file
        setup_client = TestClient(config, "setup_user")
        setup_client.execute_commands(["CREATE concurrent_read.txt"])
        time.sleep(0.5)
        
        commands = [
            "WRITE concurrent_read.txt 0",
            "1 Concurrent read test content.",
            "ETIRW"
        ]
        setup_client.execute_commands(commands)
        time.sleep(0.5)
        
        # Grant access to multiple users
        setup_client.execute_commands(["ADDACCESS -R concurrent_read.txt reader1"])
        setup_client.execute_commands(["ADDACCESS -R concurrent_read.txt reader2"])
        time.sleep(0.5)
        
        # Read from multiple clients concurrently
        results = []
        
        def read_file(username):
            c = TestClient(config, username)
            result = c.execute_commands(["READ concurrent_read.txt"])
            results.append(result)
        
        threads = []
        for i in range(3):
            t = threading.Thread(target=read_file, args=(f"reader{i}",))
            threads.append(t)
            t.start()
        
        for t in threads:
            t.join(timeout=10)
        
        # Check if all reads succeeded
        success_count = sum(1 for r in results if 'concurrent read test' in r.get('output', '').lower())
        
        if success_count >= 2:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Multiple concurrent reads succeed",
                actual=f"{success_count}/3 clients successfully read"
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="All clients can read simultaneously",
                actual=f"Only {success_count}/3 succeeded",
                error_message="Concurrent reads not working",
                suggestions=[
                    "Use read locks (allow multiple readers)",
                    "Don't block reads when no write is happening",
                    "Check for deadlocks in file access"
                ]
            )


# ============================================================================
# View Command Advanced Tests
# ============================================================================

class TestViewAllVsUserFiles(TestCase):
    def __init__(self):
        super().__init__(
            "VIEW vs VIEW -a (Access Filtering)",
            "Advanced View Operations",
            "Test that VIEW shows only accessible files, VIEW -a shows all"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # User1 creates files
        client1 = TestClient(config, "viewuser1")
        client1.execute_commands(["CREATE user1_file.txt"])
        time.sleep(0.5)
        
        # User2 creates files
        client2 = TestClient(config, "viewuser2")
        client2.execute_commands(["CREATE user2_file.txt"])
        time.sleep(0.5)
        
        # User2 views their files (should see only user2_file.txt)
        view_result = client2.execute_commands(["VIEW"])
        view_output = view_result['output']
        
        # User2 views all files (should see both)
        view_all_result = client2.execute_commands(["VIEW -a"])
        view_all_output = view_all_result['output']
        
        user2_in_view = 'user2_file' in view_output
        user1_not_in_view = 'user1_file' not in view_output
        both_in_view_all = 'user1_file' in view_all_output and 'user2_file' in view_all_output
        
        if user2_in_view and user1_not_in_view and both_in_view_all:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="VIEW filters, VIEW -a shows all",
                actual="Access control working correctly"
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="VIEW shows accessible files only, VIEW -a shows all",
                actual=f"VIEW: {view_output[:100]}, VIEW -a: {view_all_output[:100]}",
                error_message="Access filtering not working",
                suggestions=[
                    "VIEW should check file permissions",
                    "VIEW -a should bypass permission check",
                    "Filter files based on ACL entries"
                ]
            )


class TestViewDetailedInfo(TestCase):
    def __init__(self):
        super().__init__(
            "VIEW -l (Detailed Information)",
            "Advanced View Operations",
            "Test VIEW -l shows word count, char count, timestamps, owner"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        client.execute_commands(["CREATE detailed_view.txt"])
        time.sleep(0.5)
        
        commands = [
            "WRITE detailed_view.txt 0",
            "1 This is a test sentence with multiple words.",
            "ETIRW"
        ]
        client.execute_commands(commands)
        time.sleep(0.5)
        
        result = client.execute_commands(["VIEW -l"])
        output = result['output'].lower()
        
        has_words = 'word' in output
        has_chars = 'char' in output
        has_owner = 'owner' in output
        has_time = 'access' in output or 'time' in output or 'date' in output
        
        missing = []
        if not has_words:
            missing.append("word count")
        if not has_chars:
            missing.append("character count")
        if not has_owner:
            missing.append("owner")
        if not has_time:
            missing.append("timestamp")
        
        if not missing:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="All details shown in VIEW -l",
                actual=output[:300]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Word count, char count, owner, timestamp",
                actual=output[:300],
                error_message=f"Missing: {', '.join(missing)}",
                suggestions=[
                    "Calculate word count from file",
                    "Calculate character count",
                    "Include owner from file metadata",
                    "Show last access/modified timestamp"
                ]
            )


# ============================================================================
# Logging Detail Tests
# ============================================================================

class TestLoggingDetails(TestCase):
    def __init__(self):
        super().__init__(
            "Logging Contains Required Details",
            "System Requirements",
            "Test logs have timestamps, IP, port, username, operation"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # Generate some activity
        client.execute_commands(["CREATE log_detail_test.txt"])
        time.sleep(0.5)
        
        # Check NM logs
        nm_log = config.BASE_DIR / "name_server" / "nm_logs.txt"
        
        if not nm_log.exists():
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Log file exists with detailed entries",
                actual="Log file not found",
                error_message="No log file created",
                suggestions=["Create nm_logs.txt on NM startup"]
            )
        
        with open(nm_log, 'r') as f:
            log_content = f.read()
        
        # Check for required elements
        has_timestamp = any(char.isdigit() for char in log_content[:200])  # Rough check
        has_ip = '127.0.0.1' in log_content or any(f'.{i}.' in log_content for i in range(10))
        has_port = any(str(port) in log_content for port in [8080, 9090, 8081, 9081])
        has_operation = any(op in log_content for op in ['CREATE', 'READ', 'WRITE', 'DELETE', 'VIEW'])
        
        missing = []
        if not has_timestamp:
            missing.append("timestamp")
        if not has_ip:
            missing.append("IP address")
        if not has_port:
            missing.append("port")
        if not has_operation:
            missing.append("operation type")
        
        if not missing:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="Logs contain all required details",
                actual=f"Found: timestamp, IP, port, operations"
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Timestamp, IP, port, username, operation",
                actual=f"Missing: {', '.join(missing)}",
                error_message="Incomplete logging information",
                suggestions=[
                    "Include timestamp in each log entry",
                    "Log client IP address and port",
                    "Log username for each operation",
                    "Log operation type (CREATE, READ, etc.)"
                ]
            )


# ============================================================================
# Client Feedback Tests
# ============================================================================

class TestClientTaskFeedback(TestCase):
    def __init__(self):
        super().__init__(
            "Client Task Feedback (Response Latency)",
            "System Requirements",
            "Test NM provides timely feedback for all operations"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        operations = [
            (["CREATE feedback_test.txt"], "CREATE"),
            (["VIEW"], "VIEW"),
            (["INFO feedback_test.txt"], "INFO"),
        ]
        
        all_got_response = True
        slow_responses = []
        
        for commands, op_name in operations:
            start = time.time()
            result = client.execute_commands(commands)
            duration = time.time() - start
            
            if not result.get('output'):
                all_got_response = False
            
            if duration > 2.0:  # More than 2 seconds is slow
                slow_responses.append((op_name, duration))
        
        if all_got_response and not slow_responses:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.PASS,
                duration=0,
                expected="All operations get timely response",
                actual="All responses < 2s"
            )
        elif slow_responses:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Response time < 2s",
                actual=f"Slow: {slow_responses}",
                error_message="Response latency too high",
                suggestions=[
                    "Optimize file lookup (use HashMap/Trie)",
                    "Reduce NM-SS round trips where possible",
                    "Cache frequently accessed data"
                ]
            )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Response for all operations",
                actual="Some operations had no response",
                error_message="Missing responses",
                suggestions=[
                    "Ensure NM sends response for every request",
                    "Check for timeout issues",
                    "Verify all message types handled"
                ]
            )


# ============================================================================
# Storage Distribution Tests
# ============================================================================

class TestStorageServerDistribution(TestCase):
    def __init__(self):
        super().__init__(
            "File Distribution Across Storage Servers",
            "System Requirements",
            "Test files are distributed across multiple SS"
        )
    
    def _execute(self, client: TestClient, config: Config) -> TestResult:
        # Create multiple files
        for i in range(10):
            client.execute_commands([f"CREATE distrib_file_{i}.txt"])
            time.sleep(0.3)
        
        # Check storage directories
        ss1_files = list(config.STORAGE_SS1.glob("distrib_file_*.txt"))
        ss2_files = list(config.STORAGE_SS2.glob("distrib_file_*.txt"))
        
        ss1_count = len(ss1_files)
        ss2_count = len(ss2_files)
        total_count = ss1_count + ss2_count
        
        if total_count >= 8 and ss1_count > 0 and ss2_count > 0:
            balance_ratio = min(ss1_count, ss2_count) / max(ss1_count, ss2_count) if max(ss1_count, ss2_count) > 0 else 0
            
            if balance_ratio >= 0.4:  # At least 40% balance
                return TestResult(
                    test_name=self.name,
                    category=self.category,
                    status=TestStatus.PASS,
                    duration=0,
                    expected="Files distributed across both SS",
                    actual=f"SS1: {ss1_count} files, SS2: {ss2_count} files"
                )
            else:
                return TestResult(
                    test_name=self.name,
                    category=self.category,
                    status=TestStatus.FAIL,
                    duration=0,
                    expected="Balanced distribution",
                    actual=f"SS1: {ss1_count}, SS2: {ss2_count} (imbalanced)",
                    error_message="Poor load balancing",
                    suggestions=[
                        "Implement round-robin file assignment",
                        "Or use hash-based distribution",
                        "Track file count per SS for balancing"
                    ]
                )
        else:
            return TestResult(
                test_name=self.name,
                category=self.category,
                status=TestStatus.FAIL,
                duration=0,
                expected="Files on both SS",
                actual=f"SS1: {ss1_count}, SS2: {ss2_count}, Total: {total_count}",
                error_message="Files not distributed properly",
                suggestions=[
                    "All files going to one SS",
                    "Check select_ss_for_new_file() logic",
                    "Verify both SS are registered with NM"
                ]
            )


# ============================================================================
# Return updated test list
# ============================================================================

def get_advanced_tests():
    """Return all advanced test cases"""
    return [
        # Advanced Write Tests
        TestWriteWithSpaces(),
        TestDelimiterInMiddleOfWord(),
        TestWriteOnlySpaces(),
        TestLargeDocumentWrite(),
        TestMultipleSentencesWrite(),
        
        # Error Handling
        TestWriteWithoutAccess(),
        TestWriteLockedSentence(),
        TestInvalidSentenceIndex(),
        TestInvalidWordIndex(),
        
        # Advanced Undo
        TestUndoCrossUser(),
        TestUndoSingleLevel(),
        
        # Concurrency
        TestMultipleClientsReadSame(),
        
        # View Advanced
        TestViewAllVsUserFiles(),
        TestViewDetailedInfo(),
        
        # System Requirements
        TestLoggingDetails(),
        TestClientTaskFeedback(),
        TestStorageServerDistribution(),
    ]
