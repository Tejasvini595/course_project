#!/usr/bin/env python3
"""
Docs++ Test Result Analyzer
Provides detailed analysis of test failures with code-level suggestions
"""

import json
import sys
from pathlib import Path

class TestAnalyzer:
    """Analyzes test results and provides detailed debugging help"""
    
    COMMON_ISSUES = {
        "Create File": {
            "symptoms": ["File creation failed", "timeout", "no response"],
            "checks": [
                "Check if NM is receiving the CREATE command (add debug print in name_server.c)",
                "Verify NM is forwarding to SS (check MSG_SS_CREATE in protocol)",
                "Confirm SS is creating the file (check create_file() in storage_server.c)",
                "Verify file appears in storage directory (ls storage_ss1/)",
                "Check ACK is sent back from SS to NM (MSG_SS_ACK)",
                "Ensure NM updates its file list after creation"
            ],
            "code_locations": [
                "client/client.c: cmd_create()",
                "name_server/name_server.c: handle_create_file()",
                "storage_server/storage_server.c: create_file()"
            ]
        },
        
        "View Files": {
            "symptoms": ["Empty list", "no files shown", "wrong format"],
            "checks": [
                "Verify NM maintains file_locations[] array",
                "Check VIEW command parsing in client (cmd_view())",
                "Confirm NM sends MSG_FILE_LIST response",
                "Verify format matches specification (--> filename)",
                "Check permission filtering (user should see their files)"
            ],
            "code_locations": [
                "client/client.c: cmd_view()",
                "name_server/name_server.c: handle_view_files()",
                "common/protocol.h: MSG_FILE_LIST"
            ]
        },
        
        "Write to File": {
            "symptoms": ["Write failed", "content not readable", "sentence index error"],
            "checks": [
                "Verify sentence structure in FileData (storage_server.h)",
                "Check sentence parsing in parse_file_to_sentences()",
                "Confirm word index insertion logic",
                "Verify ETIRW terminates write properly",
                "Check file is saved to disk after write (save_file_to_disk())",
                "Ensure sentence delimiters are preserved (. ! ?)",
                "Verify multiple writes update indices correctly"
            ],
            "code_locations": [
                "client/client.c: cmd_write()",
                "storage_server/storage_server.c: write_to_sentence()",
                "storage_server/storage_server.c: parse_file_to_sentences()",
                "storage_server/storage_server.c: save_file_to_disk()"
            ],
            "debugging": [
                "Add printf() in write_to_sentence() to print word_index and content",
                "Print sentence structure after each write",
                "Verify file contents on disk match memory: cat storage_ss1/filename.txt"
            ]
        },
        
        "Undo": {
            "symptoms": ["Undo failed", "content not restored", "no backup"],
            "checks": [
                "Implement create_backup() before each write",
                "Store FileBackup in SS backups[] array",
                "Check undo_file_changes() restores from backup",
                "Verify only last change is undone (not full history)",
                "Ensure backup includes sentence structure, not just text"
            ],
            "code_locations": [
                "storage_server/storage_server.h: FileBackup struct",
                "storage_server/storage_server.c: create_backup()",
                "storage_server/storage_server.c: undo_file_changes()"
            ],
            "implementation": """
// Before write:
create_backup(ss, filename);

// In create_backup():
FileBackup* backup = &ss->backups[ss->backup_count++];
// Deep copy all sentences
for (int i = 0; i < file->sentence_count; i++) {
    // Copy each word in sentence
}

// In undo:
// Restore sentences from backup to file
"""
        },
        
        "Access Control": {
            "symptoms": ["ADDACCESS failed", "access not shown", "permission denied"],
            "checks": [
                "Implement FileACL structure in NM (name_server.h)",
                "Store ACL entries for each file/user combination",
                "Check check_file_permission() validates access",
                "Verify ADDACCESS -R adds read permission",
                "Verify ADDACCESS -W adds read+write permission",
                "Check REMACCESS removes user from ACL",
                "Ensure owner always has full access",
                "Include ACL info in INFO command response"
            ],
            "code_locations": [
                "name_server/name_server.h: FileACL, AccessEntry",
                "name_server/name_server.c: handle_add_access()",
                "name_server/name_server.c: handle_remove_access()",
                "name_server/name_server.c: check_file_permission()"
            ],
            "implementation": """
// In handle_add_access():
FileACL* acl = find_or_create_acl(ns, filename);
AccessEntry* entry = &acl->entries[acl->entry_count++];
strcpy(entry->username, target_user);
entry->permission = (flag == 'R') ? ACCESS_READ : ACCESS_READWRITE;

// Before any operation:
if (!check_file_permission(ns, filename, username, ACCESS_READ)) {
    return ERR_PERMISSION_DENIED;
}
"""
        },
        
        "Stream": {
            "symptoms": ["No delays", "instant output", "connection failed"],
            "checks": [
                "Implement direct SS-to-client connection",
                "Parse file into words (split on spaces)",
                "Send one word at a time with MSG_DATA_PACKET",
                "Add sleep(0.1) or usleep(100000) between words",
                "Send MSG_STOP_PACKET at end",
                "Client displays each word as received"
            ],
            "code_locations": [
                "client/client.c: cmd_stream()",
                "storage_server/storage_server.c: handle_stream_request()"
            ],
            "implementation": """
// In SS:
for (each word in file) {
    send(client_socket, word, ...);
    usleep(100000);  // 0.1 seconds
}
send_stop_packet(client_socket);

// In client:
while (recv(ss_socket, buffer, ...) > 0) {
    if (is_stop_packet(buffer)) break;
    printf("%s ", buffer);
    fflush(stdout);
}
"""
        },
        
        "Execute": {
            "symptoms": ["No output", "command not executed", "file not found"],
            "checks": [
                "NM gets file content from SS",
                "Parse content into commands (line by line)",
                "Execute each command using popen() or system()",
                "Capture stdout and stderr",
                "Send output back to client",
                "Execution happens on NM, not client or SS"
            ],
            "code_locations": [
                "client/client.c: cmd_exec()",
                "name_server/name_server.c: handle_exec_file()"
            ],
            "implementation": """
// In NM:
char content[MAX_CONTENT];
get_file_content_from_ss(ss_socket, filename, content);

char output[MAX_BUFFER];
char line[256];
FILE* fp = popen(content, "r");
while (fgets(line, sizeof(line), fp) != NULL) {
    strcat(output, line);
}
pclose(fp);

send_to_client(client_socket, output);
"""
        },
        
        "Logging": {
            "symptoms": ["No log files", "empty logs", "missing entries"],
            "checks": [
                "Open log file on server startup (fopen())",
                "Log every request received",
                "Log every response sent",
                "Include timestamp (time(), strftime())",
                "Include client IP, port, username",
                "Include operation type and filename",
                "Call fflush() after each log entry"
            ],
            "code_locations": [
                "name_server/name_server.c: LOG() macro or function",
                "storage_server/storage_server.c: LOG() macro or function"
            ],
            "implementation": """
// At startup:
FILE* log_file = fopen("nm_logs.txt", "a");

// For each operation:
time_t now = time(NULL);
struct tm* tm_info = localtime(&now);
char timestamp[64];
strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", tm_info);

fprintf(log_file, "[%s] Client: %s:%d User: %s Operation: %s File: %s\\n",
        timestamp, client_ip, client_port, username, operation, filename);
fflush(log_file);
"""
        },
        
        "Error Handling": {
            "symptoms": ["No error message", "crash on error", "unclear errors"],
            "checks": [
                "Define all error codes in protocol.h (ErrorCode enum)",
                "Check return values of all functions",
                "Send error messages back to client",
                "Don't crash on invalid input (validate first)",
                "Provide clear error messages (use error_code_to_string())",
                "Handle: file not found, permission denied, invalid index, locked sentence"
            ],
            "implementation": """
// Define errors:
typedef enum {
    ERR_SUCCESS = 0,
    ERR_FILE_NOT_FOUND,
    ERR_PERMISSION_DENIED,
    ERR_INVALID_SENTENCE,
    ERR_SENTENCE_LOCKED,
    // ... more
} ErrorCode;

// Check before operation:
if (sentence_index >= file->sentence_count) {
    return ERR_INVALID_SENTENCE;
}

// Send error to client:
Message error_msg;
error_msg.header.type = MSG_ERROR;
sprintf(error_msg.data, "Error: %s", error_code_to_string(err_code));
send(client_socket, &error_msg, ...);
"""
        }
    }
    
    def analyze_failure(self, test_name: str):
        """Provide detailed analysis for a failed test"""
        print(f"\n{'='*70}")
        print(f"DETAILED ANALYSIS: {test_name}")
        print(f"{'='*70}\n")
        
        if test_name in self.COMMON_ISSUES:
            issue = self.COMMON_ISSUES[test_name]
            
            print("🔍 Common Symptoms:")
            for symptom in issue.get("symptoms", []):
                print(f"  • {symptom}")
            
            print("\n✅ Debugging Checklist:")
            for i, check in enumerate(issue.get("checks", []), 1):
                print(f"  {i}. {check}")
            
            if "code_locations" in issue:
                print("\n📁 Code Locations to Check:")
                for location in issue["code_locations"]:
                    print(f"  • {location}")
            
            if "debugging" in issue:
                print("\n🐛 Debugging Tips:")
                for tip in issue["debugging"]:
                    print(f"  • {tip}")
            
            if "implementation" in issue:
                print("\n💻 Implementation Example:")
                print(issue["implementation"])
        else:
            print(f"No specific analysis available for: {test_name}")
            print("\nGeneral debugging steps:")
            print("  1. Check server logs (nm_logs.txt, ss_logs.txt)")
            print("  2. Add debug printf() statements")
            print("  3. Run with verbose mode: --verbose")
            print("  4. Test manually with client_app")
            print("  5. Check protocol message types match")

def main():
    if len(sys.argv) < 2:
        print("Usage: python3 analyze_failures.py <test_name>")
        print("\nAvailable tests:")
        analyzer = TestAnalyzer()
        for test in analyzer.COMMON_ISSUES.keys():
            print(f"  - {test}")
        return
    
    test_name = " ".join(sys.argv[1:])
    analyzer = TestAnalyzer()
    analyzer.analyze_failure(test_name)

if __name__ == "__main__":
    main()
