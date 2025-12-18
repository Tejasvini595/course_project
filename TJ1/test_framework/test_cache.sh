#!/bin/bash
# Test only the new cache-specific tests

echo "======================================================================"
echo "CACHE-SPECIFIC TEST RUNNER"
echo "======================================================================"
echo ""
echo "Running 7 detailed cache validation tests..."
echo ""

python3 test_runner.py --category "Efficient Search - Cache" --verbose

echo ""
echo "======================================================================"
echo "For full test suite including all bonus features:"
echo "  python3 test_runner.py"
echo ""
echo "For all efficient search tests (hash/trie/cache):"
echo "  python3 test_runner.py --category 'Efficient Search'"
echo "======================================================================"
