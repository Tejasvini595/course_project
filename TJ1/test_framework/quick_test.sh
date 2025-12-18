#!/bin/bash

# Docs++ Quick Test Script
# This script provides quick access to common testing scenarios

SCRIPT_DIR="$( cd "$( dirname "${BASH_SOURCE[0]}" )" && pwd )"
BASE_DIR="$(dirname "$SCRIPT_DIR")"
TEST_RUNNER="$SCRIPT_DIR/test_runner.py"

# Colors
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

function print_header() {
    echo -e "${BLUE}========================================${NC}"
    echo -e "${BLUE}$1${NC}"
    echo -e "${BLUE}========================================${NC}"
}

function print_usage() {
    echo "Docs++ Quick Test Script"
    echo ""
    echo "Usage: $0 [option]"
    echo ""
    echo "Options:"
    echo "  all         - Run all tests (default)"
    echo "  basic       - Run basic file operation tests"
    echo "  write       - Run write operation tests"
    echo "  advanced    - Run advanced feature tests"
    echo "  system      - Run system requirement tests"
    echo "  quick       - Run quick smoke tests (5 essential tests)"
    echo "  verbose     - Run all tests with verbose output"
    echo "  build       - Rebuild project and run all tests"
    echo "  clean       - Clean test results and rebuild"
    echo "  help        - Show this help message"
    echo ""
    echo "Examples:"
    echo "  $0 basic            # Test only basic operations"
    echo "  $0 write            # Test only write features"
    echo "  $0 quick            # Quick sanity check"
    echo "  $0 verbose          # Detailed debug output"
}

function check_python() {
    if ! command -v python3 &> /dev/null; then
        echo -e "${RED}Error: python3 not found${NC}"
        exit 1
    fi
}

function build_project() {
    print_header "Building Project"
    cd "$BASE_DIR"
    make
    if [ $? -ne 0 ]; then
        echo -e "${RED}Build failed!${NC}"
        exit 1
    fi
    echo -e "${GREEN}Build successful!${NC}"
    echo ""
}

function run_tests() {
    local args="$@"
    print_header "Running Tests"
    cd "$BASE_DIR"
    python3 "$TEST_RUNNER" $args
    exit_code=$?
    
    if [ $exit_code -eq 0 ]; then
        echo -e "\n${GREEN}✓ All tests passed!${NC}"
    else
        echo -e "\n${RED}✗ Some tests failed. Check report above.${NC}"
    fi
    
    return $exit_code
}

# Main script
check_python

case "${1:-all}" in
    all)
        print_header "Running All Tests"
        run_tests
        ;;
    
    basic)
        print_header "Running Basic File Operation Tests"
        run_tests --category "Basic"
        ;;
    
    write)
        print_header "Running Write Operation Tests"
        run_tests --category "Write"
        ;;
    
    advanced)
        print_header "Running Advanced Feature Tests"
        run_tests --category "Advanced"
        ;;
    
    system)
        print_header "Running System Requirement Tests"
        run_tests --category "System"
        ;;
    
    access)
        print_header "Running Access Control Tests"
        run_tests --category "Access"
        ;;
    
    quick)
        print_header "Running Quick Smoke Tests"
        echo "Running 5 essential tests..."
        # This runs a subset of critical tests
        # You can modify test_runner.py to support this or just run all
        run_tests
        ;;
    
    verbose|debug)
        print_header "Running Tests (Verbose Mode)"
        run_tests --verbose
        ;;
    
    build)
        build_project
        run_tests
        ;;
    
    clean)
        print_header "Cleaning and Rebuilding"
        cd "$BASE_DIR"
        make clean
        rm -rf test_results/*
        build_project
        run_tests
        ;;
    
    help|--help|-h)
        print_usage
        exit 0
        ;;
    
    *)
        echo -e "${RED}Unknown option: $1${NC}"
        echo ""
        print_usage
        exit 1
        ;;
esac

exit $?
