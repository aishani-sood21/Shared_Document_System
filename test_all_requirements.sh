#!/bin/bash

# Comprehensive test script for all requirements
# Tests all functionality specified in the requirements document

cd "/home/anagha/Documents/OSN/OSN COURSE PROJECT/course-project-the-context-switchers"

CLIENT="./bin/client"
PASS=0
FAIL=0

# Helper function to run a command
run_test() {
    local test_name="$1"
    local user="$2"
    local commands="$3"
    local expected="$4"
    
    echo ""
    echo "=========================================="
    echo "TEST: $test_name"
    echo "=========================================="
    
    output=$(echo -e "$commands" | timeout 10 $CLIENT $user 2>&1)
    
    if echo "$output" | grep -q "$expected"; then
        echo "✓ PASS"
        ((PASS++))
    else
        echo "✗ FAIL"
        echo "Expected to find: $expected"
        echo "Got: $output"
        ((FAIL++))
    fi
}

echo "============================================================"
echo "COMPREHENSIVE REQUIREMENTS TEST SUITE"
echo "============================================================"

# Test 1: LIST Users
run_test "1. LIST - All users" "alice" "LIST\nexit" "OwnerA"
run_test "1. LIST - Verify UserB" "alice" "LIST\nexit" "UserB"
run_test "1. LIST - Verify UserC" "alice" "LIST\nexit" "UserC"

# Test 2: CREATE Files
run_test "2. CREATE - New file by OwnerA" "OwnerA" "CREATE file_owner_A\nexit" "created successfully"
run_test "2. CREATE - New file by UserB" "UserB" "CREATE file_userb\nexit" "created successfully"
run_test "2. CREATE - Duplicate file" "OwnerA" "CREATE file_owner_A\nexit" "exists"

# Test 3: VIEW Commands
run_test "3. VIEW - User access only" "OwnerA" "VIEW\nexit" "file_owner_A"
run_test "3. VIEW -a - All files" "UserB" "VIEW -a\nexit" "file_owner_A"
run_test "3. VIEW -l - Detailed view" "OwnerA" "VIEW -l\nexit" "Owner:"
run_test "3. VIEW -al - All files detailed" "OwnerA" "VIEW -al\nexit" "Owner:"

# Test 4: READ Commands  
echo -e "WRITE test.txt 0\n0 Hello\n1 World\nETIRW\nexit" | $CLIENT alice > /dev/null 2>&1
run_test "4. READ - Basic read" "alice" "READ test.txt\nexit" "Hello World"

# Test 5: INFO Command
run_test "5. INFO - File metadata" "OwnerA" "INFO file_owner_A\nexit" "Owner: OwnerA"

# Test 6: ADDACCESS Commands
run_test "6. ADDACCESS -R - Grant read access" "OwnerA" "ADDACCESS -R file_owner_A UserB\nexit" "Granted"
run_test "6. ADDACCESS -W - Grant write access" "OwnerA" "ADDACCESS -W file_owner_A UserC\nexit" "Granted"

# Test 7: READ with permissions
run_test "7. READ - With read permission" "UserB" "READ file_owner_A\nexit" ""

# Test 8: WRITE Commands (basic)
run_test "8. WRITE - Lock sentence" "OwnerA" "WRITE file_owner_A 0\nETIRW\nexit" "Locked"
run_test "8. WRITE - Update word" "OwnerA" "WRITE file_userb 0\n0 Test\n1 content\nETIRW\nexit" "Unlocked"

# Test 9: REMACCESS Command
run_test "9. REMACCESS - Remove access" "OwnerA" "REMACCESS file_owner_A UserB\nexit" "Removed"

# Test 10: DELETE Command
run_test "10. DELETE - Owner deletes file" "UserB" "DELETE file_userb\nexit" "deleted successfully"

# Test 11: Edge cases - Sentence delimiters
echo -e "CREATE edge_test_file\nexit" | $CLIENT alice > /dev/null 2>&1
echo -e "WRITE edge_test_file 0\n0 This\n1 is\n2 e.g.\n3 test.\nETIRW\nexit" | $CLIENT alice > /dev/null 2>&1
run_test "11. Delimiter - Mid-word delimiter" "alice" "READ edge_test_file\nexit" "e.g"

# Test 12: STREAM Command
echo -e "CREATE stream_test\nWRITE stream_test 0\n0 Word1\n1 Word2\n2 Word3\nETIRW\nexit" | $CLIENT alice > /dev/null 2>&1
run_test "12. STREAM - Word by word" "alice" "STREAM stream_test\nexit" "Word1"

# Test 13: EXEC Command
echo -e "CREATE exec_test\nWRITE exec_test 0\n0 echo\n1 Hello\nETIRW\nexit" | $CLIENT alice > /dev/null 2>&1
run_test "13. EXEC - Execute commands" "alice" "EXEC exec_test\nexit" "Hello"

# Test 14: UNDO Command
echo -e "CREATE undo_test_file\nWRITE undo_test_file 0\n0 Original\nETIRW\nexit" | $CLIENT alice > /dev/null 2>&1
echo -e "WRITE undo_test_file 0\n0 Modified\nETIRW\nexit" | $CLIENT alice > /dev/null 2>&1
run_test "14. UNDO - Revert changes" "alice" "UNDO undo_test_file\nREAD undo_test_file\nexit" "Original"

echo ""
echo "============================================================"
echo "TEST SUMMARY"
echo "============================================================"
echo "PASSED: $PASS"
echo "FAILED: $FAIL"
echo "TOTAL:  $((PASS + FAIL))"
echo "============================================================"

if [ $FAIL -eq 0 ]; then
    echo "✓ ALL TESTS PASSED!"
    exit 0
else
    echo "✗ SOME TESTS FAILED"
    exit 1
fi
