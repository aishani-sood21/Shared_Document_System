#!/bin/bash
# Complete Docs++ System Test - Tests all features including bonus functionalities

echo "=========================================="
echo "Complete Docs++ System Test"
echo "=========================================="

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Cleanup
cleanup() {
    echo -e "${YELLOW}Cleaning up...${NC}"
    pkill -f "bin/nameserver" 2>/dev/null
    pkill -f "bin/storageserver" 2>/dev/null
    sleep 1
    rm -f test_*.txt replica_*.txt folder_*.txt checkpoint_*.txt access_*.txt 2>/dev/null
}

trap cleanup EXIT

# Start servers
echo -e "${GREEN}Starting servers...${NC}"
./bin/nameserver 8000 > /dev/null 2>&1 &
NS_PID=$!
sleep 2

./bin/storageserver 127.0.0.1 8000 9001 > /dev/null 2>&1 &
SS1_PID=$!
sleep 1

./bin/storageserver 127.0.0.1 8000 9002 > /dev/null 2>&1 &
SS2_PID=$!
sleep 2

echo -e "${GREEN}Servers started (NS: $NS_PID, SS1: $SS1_PID, SS2: $SS2_PID)${NC}"

# Test counter
PASS=0
FAIL=0

run_test() {
    local test_name="$1"
    local user="$2"
    local command="$3"
    local expected="$4"
    
    echo -e "\n${YELLOW}Test: $test_name${NC}"
    result=$(echo -e "$command" | timeout 5 ./bin/client "$user" 2>&1 | grep -v "^>" | grep -v "Type 'help'" | grep -v "Docs++ Client")
    
    if echo "$result" | grep -q "$expected"; then
        echo -e "${GREEN}✓ PASS${NC}"
        ((PASS++))
    else
        echo -e "${RED}✗ FAIL${NC}"
        echo "Expected: $expected"
        echo "Got: $result"
        ((FAIL++))
    fi
}

echo ""
echo "=========================================="
echo "CORE FUNCTIONALITY TESTS"
echo "=========================================="

# Test 1: File Creation
run_test "File Creation" "alice" "CREATE test1.txt\nexit" "ok"

# Test 2: List Files
run_test "List Files" "alice" "LIST\nexit" "test1.txt"

# Test 3: Read Empty File
run_test "Read Empty File" "alice" "READ test1.txt\nexit" "Empty file"

# Test 4: Write to File
run_test "Write to File" "alice" "WRITE test1.txt 0\nHello World\n.\nexit" "written"

# Test 5: Read File Content
run_test "Read File Content" "alice" "READ test1.txt\nexit" "Hello World"

# Test 6: File Info
run_test "File Info" "alice" "INFO test1.txt\nexit" "Owner: alice"

# Test 7: Stream File
run_test "Stream File" "alice" "STREAM test1.txt\nexit" "Hello World"

# Test 8: Add Read Access
run_test "Add Read Access" "alice" "CREATE test2.txt\nADDACCESS -R test2.txt bob\nexit" "Access granted"

# Test 9: Add Write Access
run_test "Add Write Access" "alice" "ADDACCESS -W test2.txt bob\nexit" "Access granted"

# Test 10: Bob Reads Shared File
run_test "Read with Permission" "bob" "READ test2.txt\nexit" "Empty file"

# Test 11: Remove Access
run_test "Remove Access" "alice" "REMACCESS test2.txt bob\nexit" "removed"

# Test 12: Bob Cannot Read After Removal
run_test "Read without Permission" "bob" "READ test2.txt\nexit" "permission denied"

# Test 13: Undo Operation
run_test "Undo Write" "alice" "WRITE test1.txt 0\nNew text\n.\nUNDO test1.txt\nexit" "Undo successful"

# Test 14: Delete File
run_test "Delete File" "alice" "DELETE test1.txt\nexit" "deleted"

echo ""
echo "=========================================="
echo "BONUS: FOLDER HIERARCHY TESTS"
echo "=========================================="

# Test 15: Create Root Folder
run_test "Create Root Folder" "alice" "CREATEFOLDER /projects\nexit" "Folder created"

# Test 16: Create Subfolder
run_test "Create Subfolder" "alice" "CREATEFOLDER /projects/docs\nexit" "Folder created"

# Test 17: Move File to Folder
run_test "Move File to Folder" "alice" "CREATE folder_test.txt\nMOVE folder_test.txt /projects\nexit" "moved"

# Test 18: View Folder Contents
run_test "View Folder Contents" "alice" "VIEWFOLDER /projects\nexit" "folder_test.txt"

# Test 19: View Subfolder
run_test "View Subfolder" "alice" "VIEWFOLDER /projects/docs\nexit" "Files in folder"

echo ""
echo "=========================================="
echo "BONUS: CHECKPOINT TESTS"
echo "=========================================="

# Test 20: Create Checkpoint
run_test "Create Checkpoint" "alice" "CREATE checkpoint_test.txt\nWRITE checkpoint_test.txt 0\nVersion 1\n.\nCHECKPOINT checkpoint_test.txt v1\nexit" "Checkpoint created"

# Test 21: Create Another Checkpoint
run_test "Create Second Checkpoint" "alice" "WRITE checkpoint_test.txt 0\nVersion 2\n.\nCHECKPOINT checkpoint_test.txt v2\nexit" "Checkpoint created"

# Test 22: List Checkpoints
run_test "List Checkpoints" "alice" "LISTCHECKPOINTS checkpoint_test.txt\nexit" "v1"

# Test 23: View Checkpoint
run_test "View Checkpoint" "alice" "VIEWCHECKPOINT checkpoint_test.txt v1\nexit" "Version 1"

# Test 24: Revert to Checkpoint
run_test "Revert to Checkpoint" "alice" "REVERT checkpoint_test.txt v1\nexit" "Revert successful"

echo ""
echo "=========================================="
echo "BONUS: ACCESS REQUEST TESTS"
echo "=========================================="

# Test 25: Request Access
run_test "Request Access" "bob" "CREATE access_test.txt\nexit\n" "ok"
run_test "Bob Creates Private File" "bob" "CREATE bob_private.txt\nexit" "ok"
run_test "Alice Requests Access" "alice" "REQUESTACCESS bob_private.txt read\nexit" "request submitted"

# Test 26: View Requests
run_test "View Access Requests" "bob" "VIEWREQUESTS\nexit" "bob_private.txt"

# Get request ID from nameserver log
sleep 1
REQUEST_ID=$(grep "Access request created" nameserver.log | tail -1 | grep -oE 'req_[0-9]+_[0-9]+' | head -1)

if [ -n "$REQUEST_ID" ]; then
    # Test 27: Approve Request
    run_test "Approve Access Request" "bob" "APPROVEREQUEST $REQUEST_ID\nexit" "approved"
    
    # Test 28: Alice Can Now Read
    run_test "Read After Approval" "alice" "READ bob_private.txt\nexit" "Empty file"
else
    echo -e "${RED}Could not extract request ID${NC}"
    ((FAIL+=2))
fi

# Test 29: Deny Request
run_test "Carol Requests Access" "carol" "REQUESTACCESS bob_private.txt write\nexit" "request submitted"
sleep 1
REQUEST_ID2=$(grep "Access request created" nameserver.log | tail -1 | grep -oE 'req_[0-9]+_[0-9]+' | head -1)

if [ -n "$REQUEST_ID2" ]; then
    run_test "Deny Access Request" "bob" "DENYREQUEST $REQUEST_ID2\nexit" "denied"
    run_test "Carol Cannot Write" "carol" "WRITE bob_private.txt 0\ntest\n.\nexit" "permission denied"
else
    echo -e "${RED}Could not extract second request ID${NC}"
    ((FAIL+=2))
fi

echo ""
echo "=========================================="
echo "BONUS: REPLICATION & FAULT TOLERANCE TESTS"
echo "=========================================="

# Test 30: File Creation with Replication
run_test "Create Replicated File" "alice" "CREATE replica_test.txt\nWRITE replica_test.txt 0\nReplicated content\n.\nexit" "written"

# Check if replication happened
sleep 1
if grep -q "replicated to storage" nameserver.log; then
    echo -e "${GREEN}✓ Replication logged${NC}"
    ((PASS++))
else
    echo -e "${YELLOW}⚠ No replication log (might need multiple storage servers)${NC}"
fi

# Test 31: Read Replicated File
run_test "Read Replicated File" "alice" "READ replica_test.txt\nexit" "Replicated content"

# Test 32: Simulate Primary Failure and Failover
echo -e "\n${YELLOW}Simulating storage server failure...${NC}"
kill $SS1_PID 2>/dev/null
sleep 3

# Test 33: Read After Failover
run_test "Read After Primary Failure" "alice" "READ replica_test.txt\nexit" "Replicated content"

# Check if failover happened
if grep -q "promoted replica\|no active storage" nameserver.log; then
    echo -e "${GREEN}✓ Failover mechanism activated${NC}"
    ((PASS++))
else
    echo -e "${YELLOW}⚠ No failover log${NC}"
fi

# Test 34: Restart Failed Server
echo -e "\n${YELLOW}Restarting failed storage server...${NC}"
./bin/storageserver 127.0.0.1 8000 9001 > /dev/null 2>&1 &
SS1_PID=$!
sleep 3

echo ""
echo "=========================================="
echo "ADDITIONAL EDGE CASES"
echo "=========================================="

# Test 35: Owner Cannot Remove Own Access
run_test "Owner Cannot Remove Own Access" "alice" "CREATE owner_test.txt\nREMACCESS owner_test.txt alice\nexit" "cannot remove"

# Test 36: Non-owner Cannot Delete
run_test "Non-owner Cannot Delete" "bob" "DELETE owner_test.txt\nexit" "permission denied"

# Test 37: File Already Exists
run_test "Cannot Create Duplicate File" "alice" "CREATE test2.txt\nexit" "file exists"

# Test 38: Read Non-existent File
run_test "Read Non-existent File" "alice" "READ nonexistent.txt\nexit" "not found"

# Test 39: Checkpoint Non-existent File
run_test "Checkpoint Non-existent File" "alice" "CHECKPOINT nonexistent.txt v1\nexit" "not found"

# Test 40: Invalid Folder Path
run_test "Move to Non-existent Folder" "alice" "MOVE owner_test.txt /invalid\nexit" "not found"

echo ""
echo "=========================================="
echo "TEST SUMMARY"
echo "=========================================="
echo -e "${GREEN}Passed: $PASS${NC}"
echo -e "${RED}Failed: $FAIL${NC}"
echo -e "Total: $((PASS + FAIL))"

if [ $FAIL -eq 0 ]; then
    echo -e "\n${GREEN}All tests passed! ✓${NC}"
else
    echo -e "\n${YELLOW}Some tests failed. Check the output above.${NC}"
fi

echo ""
echo "Check nameserver.log for detailed server logs"
echo "Check storageserver.log for storage server logs"
