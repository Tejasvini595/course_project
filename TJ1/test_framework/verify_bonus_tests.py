#!/usr/bin/env python3
"""
Quick verification that bonus tests load correctly
"""
import sys

def verify_bonus_tests():
    print("=" * 70)
    print("BONUS TESTS VERIFICATION")
    print("=" * 70)
    
    try:
        from bonus_tests import BONUS_TEST_CLASSES
        print(f"\n✅ Successfully imported bonus_tests module")
        print(f"✅ Found {len(BONUS_TEST_CLASSES)} test classes\n")
        
        # Group by category
        categories = {}
        for test_class in BONUS_TEST_CLASSES:
            test = test_class()
            category = test.category
            if category not in categories:
                categories[category] = []
            categories[category].append(test.name)
        
        print("📋 Test Breakdown by Category:\n")
        total = 0
        for category, tests in sorted(categories.items()):
            print(f"  {category} ({len(tests)} tests):")
            for test_name in tests:
                print(f"    • {test_name}")
                total += 1
            print()
        
        print(f"✅ Total: {total} bonus feature tests")
        print("\n" + "=" * 70)
        print("All bonus tests loaded successfully!")
        print("=" * 70)
        
        # Show marks breakdown
        print("\n💰 Marks Distribution:")
        marks = {
            "Hierarchical Folders": (4, 10),
            "Checkpoints": (4, 15),
            "Access Requests": (4, 5),
            "Efficient Search": (4, 15),
            "Fault Tolerance": (3, 15)
        }
        
        total_tests = 0
        total_marks = 0
        for cat, (tests, m) in marks.items():
            print(f"  {cat:25s} {tests:2d} tests × ~{m/tests:4.1f} marks = {m:2d} marks")
            total_tests += tests
            total_marks += m
        print(f"  {'─' * 54}")
        print(f"  {'TOTAL':25s} {total_tests:2d} tests = {total_marks:2d} marks")
        
        return 0
        
    except ImportError as e:
        print(f"\n❌ Failed to import bonus_tests: {e}")
        return 1
    except Exception as e:
        print(f"\n❌ Error during verification: {e}")
        import traceback
        traceback.print_exc()
        return 1

if __name__ == "__main__":
    sys.exit(verify_bonus_tests())
