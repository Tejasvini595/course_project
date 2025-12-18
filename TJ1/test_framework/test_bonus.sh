#!/bin/bash
# Quick test script to verify bonus tests are working

echo "======================================================================"
echo "BONUS TESTS - QUICK VERIFICATION"
echo "======================================================================"
echo ""

# Check if bonus_tests.py exists
if [ ! -f "bonus_tests.py" ]; then
    echo "❌ ERROR: bonus_tests.py not found!"
    exit 1
fi

# Verify tests load
echo "1. Verifying test imports..."
python3 verify_bonus_tests.py
if [ $? -ne 0 ]; then
    echo "❌ Import verification failed!"
    exit 1
fi

echo ""
echo "======================================================================"
echo "✅ All bonus tests verified successfully!"
echo "======================================================================"
echo ""
echo "To run the full test suite with bonus tests:"
echo "  python3 test_runner.py"
echo ""
echo "To run specific bonus categories:"
echo "  python3 test_runner.py --category 'Hierarchical Folders'"
echo "  python3 test_runner.py --category 'Checkpoints'"
echo "  python3 test_runner.py --category 'Access Requests'"
echo "  python3 test_runner.py --category 'Efficient Search'"
echo "  python3 test_runner.py --category 'Fault Tolerance'"
echo ""
echo "For verbose debugging:"
echo "  python3 test_runner.py --verbose --category 'Checkpoints'"
echo ""
