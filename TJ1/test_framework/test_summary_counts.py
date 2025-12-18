#!/usr/bin/env python3
"""
Test the summary counting logic
"""
import sys
sys.path.insert(0, '.')

from test_runner import TestSummary, TestResult, TestStatus

# Create a test summary
summary = TestSummary()

print("Testing TestSummary counting logic...")
print(f"Initial state: total={summary.total}, passed={summary.passed}, failed={summary.failed}, skipped={summary.skipped}, errors={summary.errors}")

# Add some test results
test_cases = [
    TestStatus.PASS,
    TestStatus.PASS,
    TestStatus.FAIL,
    TestStatus.PASS,
    TestStatus.SKIP,
    TestStatus.ERROR,
    TestStatus.PASS,
    TestStatus.FAIL,
]

for i, status in enumerate(test_cases):
    result = TestResult(
        test_name=f"Test {i+1}",
        category="Test Category",
        status=status,
        duration=0.1
    )
    summary.add_result(result)
    print(f"After adding {status.value}: total={summary.total}, passed={summary.passed}, failed={summary.failed}, skipped={summary.skipped}, errors={summary.errors}")

print(f"\nFinal counts:")
print(f"  Total: {summary.total}")
print(f"  Passed: {summary.passed}")
print(f"  Failed: {summary.failed}")
print(f"  Skipped: {summary.skipped}")
print(f"  Errors: {summary.errors}")
print(f"  Sum: {summary.passed + summary.failed + summary.skipped + summary.errors}")

if summary.total == len(test_cases):
    print(f"\n✅ Total count correct: {summary.total} == {len(test_cases)}")
else:
    print(f"\n❌ Total count WRONG: {summary.total} != {len(test_cases)}")

expected = {'PASS': 4, 'FAIL': 2, 'SKIP': 1, 'ERROR': 1}
actual = {
    'PASS': summary.passed,
    'FAIL': summary.failed,
    'SKIP': summary.skipped,
    'ERROR': summary.errors
}

if expected == actual:
    print(f"✅ Status counts correct: {actual}")
else:
    print(f"❌ Status counts WRONG:")
    print(f"  Expected: {expected}")
    print(f"  Actual: {actual}")
