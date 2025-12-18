#!/usr/bin/env python3
"""
Quick debug script to test EXEC command manually
"""
import subprocess
import time
import sys
import os

# Add parent directory to path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from test_config import *

def test_exec():
    base_dir = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    client_exec = os.path.join(base_dir, CLIENT_EXECUTABLE)
    
    # Prepare commands
    commands = [
        "testuser",  # Username
        "CREATE exec_debug.txt",
        "WRITE exec_debug.txt 0",
        "1 echo Hello from exec!",
        "ETIRW",
        "EXEC exec_debug.txt",
        "EXIT"
    ]
    
    input_data = "\n".join(commands) + "\n"
    
    print("=" * 70)
    print("Testing EXEC command manually")
    print("=" * 70)
    print("\nInput commands:")
    for cmd in commands:
        print(f"  {cmd}")
    print()
    
    try:
        result = subprocess.run(
            [client_exec, NM_IP, str(NM_CLIENT_PORT)],
            input=input_data,
            capture_output=True,
            text=True,
            timeout=10,
            cwd=base_dir
        )
        
        print("STDOUT:")
        print("-" * 70)
        print(result.stdout)
        print("-" * 70)
        
        if result.stderr:
            print("\nSTDERR:")
            print("-" * 70)
            print(result.stderr)
            print("-" * 70)
        
        print(f"\nReturn code: {result.returncode}")
        
        # Check if expected output is present
        if 'Hello from exec' in result.stdout or 'hello from exec' in result.stdout.lower():
            print("\n✅ SUCCESS: Found 'Hello from exec' in output")
        else:
            print("\n❌ FAIL: 'Hello from exec' NOT found in output")
            print(f"\nSearching for 'exec' in output:")
            for line in result.stdout.split('\n'):
                if 'exec' in line.lower():
                    print(f"  > {line}")
        
    except subprocess.TimeoutExpired:
        print("❌ Command timed out!")
    except Exception as e:
        print(f"❌ Error: {e}")

if __name__ == "__main__":
    test_exec()
