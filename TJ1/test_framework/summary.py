#!/usr/bin/env python3
"""
Quick test statistics and summary viewer
"""

import os
import sys
import glob
from pathlib import Path
from datetime import datetime

def print_banner():
    print("""
╔══════════════════════════════════════════════════════════════════╗
║            DOCS++ TEST FRAMEWORK - QUICK SUMMARY               ║
╚══════════════════════════════════════════════════════════════════╝
""")

def show_latest_results():
    """Show results from the most recent test run"""
    base_dir = Path(__file__).parent.parent
    results_dir = base_dir / "test_results"
    
    if not results_dir.exists():
        print("❌ No test results found. Run tests first:")
        print("   python3 test_framework/test_runner.py")
        return
    
    log_files = sorted(results_dir.glob("test_run_*.log"), key=os.path.getmtime, reverse=True)
    
    if not log_files:
        print("❌ No test results found.")
        return
    
    latest = log_files[0]
    print(f"📄 Latest test run: {latest.name}")
    print(f"   {datetime.fromtimestamp(latest.stat().st_mtime).strftime('%Y-%m-%d %H:%M:%S')}")
    print()
    
    # Parse the log file
    with open(latest, 'r') as f:
        content = f.read()
    
    # Extract summary
    if "Total Tests:" in content:
        for line in content.split('\n'):
            if any(key in line for key in ['Total Tests:', 'Passed:', 'Failed:', 'Duration:']):
                print(f"   {line.strip()}")
    
    print()
    print("📊 For detailed analysis:")
    print(f"   cat {latest}")
    print()
    print("🔍 To analyze specific failures:")
    print("   python3 test_framework/analyze_failures.py \"Test Name\"")

def show_test_history():
    """Show history of test runs"""
    base_dir = Path(__file__).parent.parent
    results_dir = base_dir / "test_results"
    
    if not results_dir.exists():
        return
    
    log_files = sorted(results_dir.glob("test_run_*.log"), key=os.path.getmtime, reverse=True)
    
    if not log_files:
        return
    
    print("📈 Test Run History:")
    print()
    print("   Timestamp            | Tests | Pass | Fail | Score")
    print("   ---------------------|-------|------|------|-------")
    
    for log_file in log_files[:10]:  # Show last 10
        timestamp = datetime.fromtimestamp(log_file.stat().st_mtime).strftime('%Y-%m-%d %H:%M')
        
        with open(log_file, 'r') as f:
            content = f.read()
        
        # Extract stats
        total = passed = failed = 0
        for line in content.split('\n'):
            if 'Total Tests:' in line:
                total = int(line.split(':')[1].strip())
            elif 'Passed:' in line:
                passed = int(line.split(':')[1].strip())
            elif 'Failed:' in line:
                failed = int(line.split(':')[1].strip())
        
        score = f"{(passed/total*100):.0f}%" if total > 0 else "N/A"
        
        print(f"   {timestamp} |  {total:3d}  |  {passed:2d}  |  {failed:2d}  | {score:>5s}")
    
    print()

def show_quick_commands():
    """Show quick command reference"""
    print("🎮 Quick Commands:")
    print()
    print("   Run all tests:")
    print("   $ python3 test_framework/test_runner.py")
    print()
    print("   Run specific category:")
    print("   $ python3 test_framework/test_runner.py --category \"Basic\"")
    print()
    print("   Quick test script:")
    print("   $ ./test_framework/quick_test.sh [all|basic|write|advanced]")
    print()
    print("   Verbose mode:")
    print("   $ python3 test_framework/test_runner.py --verbose")
    print()

def main():
    print_banner()
    show_latest_results()
    show_test_history()
    show_quick_commands()
    
    print("📚 Documentation:")
    print("   test_framework/README.md           - Main documentation")
    print("   test_framework/TEST_CHECKLIST.md   - Coverage checklist")
    print("   test_framework/README_TESTING.md   - Detailed guide")
    print()

if __name__ == "__main__":
    main()
