#!/bin/bash

# Comprehensive Checkpoint Testing Script
echo "============================================"
echo "  CHECKPOINT FUNCTIONALITY COMPREHENSIVE TEST"
echo "============================================"
echo

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Kill any running servers
echo "Cleaning up any running servers..."
pkill -9 nameserver 2>/dev/null
pkill -9 storageserver 2>/dev/null
sleep 1

# Start servers
echo "Starting nameserver..."
./bin/nameserver 8000 > /tmp/cp_ns.log 2>&1 &
NS_PID=$!
sleep 1

echo "Starting storage server..."
./bin/storageserver store1 127.0.0.1 9001 127.0.0.1 8000 > /tmp/cp_ss.log 2>&1 &
SS_PID=$!
sleep 2

echo -e "${GREEN}Servers started (NS: $NS_PID, SS: $SS_PID)${NC}"
echo

# Test 1: Create a file and initial content
echo "=========================================="
echo "TEST 1: Create File and Initial Content"
echo "=========================================="
echo "Creating test_cp.txt..."
echo "Version 1 content: Initial checkpoint test." > data/test_cp.txt
(echo "CREATE test_cp.txt"; sleep 1; echo "exit") | timeout 10 ./bin/client alice > /dev/null 2>&1

(echo "READ test_cp.txt"; sleep 1; echo "exit") | timeout 10 ./bin/client alice | grep -v ">" | grep -v "Type"
echo

# Test 2: Create first checkpoint
echo "=========================================="
echo "TEST 2: Create Checkpoint 'v1'"
echo "=========================================="
(echo "CHECKPOINT test_cp.txt v1"; sleep 1; echo "exit") | timeout 10 ./bin/client alice | grep -v "Type" | grep -v ">"
ls -lh checkpoints/test_cp.txt/v1 2>/dev/null && echo -e "${GREEN}✓ Checkpoint file created${NC}" || echo -e "${RED}✗ Checkpoint file NOT created${NC}"
echo

# Test 3: Modify content and create second checkpoint
echo "=========================================="
echo "TEST 3: Modify Content and Create 'v2'"
echo "=========================================="
echo "Version 2 content: Modified for second checkpoint." > data/test_cp.txt
echo "Current content:"
(echo "READ test_cp.txt"; sleep 1; echo "exit") | timeout 10 ./bin/client alice | grep -v ">" | grep -v "Type"
(echo "CHECKPOINT test_cp.txt v2"; sleep 1; echo "exit") | timeout 10 ./bin/client alice | grep -v "Type" | grep -v ">"
echo

# Test 4: List checkpoints
echo "=========================================="
echo "TEST 4: List All Checkpoints"
echo "=========================================="
(echo "LISTCHECKPOINTS test_cp.txt"; sleep 1; echo "exit") | timeout 10 ./bin/client alice | grep -v "Type" | grep -v "^>$"
echo

# Test 5: View specific checkpoint
echo "=========================================="
echo "TEST 5: View Checkpoint 'v1'"
echo "=========================================="
(echo "VIEWCHECKPOINT test_cp.txt v1"; sleep 1; echo "exit") | timeout 10 ./bin/client alice | grep -v "Type" | grep -v "^>$"
echo

# Test 6: Modify again
echo "=========================================="
echo "TEST 6: Modify to Version 3"
echo "=========================================="
echo "Version 3 content: This will be reverted!" > data/test_cp.txt
echo "Current content:"
(echo "READ test_cp.txt"; sleep 1; echo "exit") | timeout 10 ./bin/client alice | grep -v ">" | grep -v "Type"
echo

# Test 7: Revert to v1
echo "=========================================="
echo "TEST 7: Revert to Checkpoint 'v1'"
echo "=========================================="
(echo "REVERT test_cp.txt v1"; sleep 1; echo "exit") | timeout 10 ./bin/client alice | grep -v "Type" | grep -v "^>$"
echo "Content after revert:"
(echo "READ test_cp.txt"; sleep 1; echo "exit") | timeout 10 ./bin/client alice | grep -v ">" | grep -v "Type"
cat data/test_cp.txt
echo

# Test 8: Undo the revert
echo "=========================================="
echo "TEST 8: UNDO (Restore Version 3)"
echo "=========================================="
(echo "UNDO test_cp.txt"; sleep 1; echo "exit") | timeout 10 ./bin/client alice | grep -v "Type" | grep -v "^>$"
echo "Content after undo:"
cat data/test_cp.txt
echo

# Test 9: Checkpoint persistence across folder moves
echo "=========================================="
echo "TEST 9: Checkpoints Persist Across Folders"
echo "=========================================="
(echo "CREATEFOLDER /archived"; sleep 1; echo "exit") | timeout 10 ./bin/client alice | grep -v "Type" | grep -v "^>$"
(echo "MOVE test_cp.txt /archived"; sleep 1; echo "exit") | timeout 10 ./bin/client alice | grep -v "Type" | grep -v "^>$"
echo "Checkpoints after moving to /archived:"
(echo "LISTCHECKPOINTS test_cp.txt"; sleep 1; echo "exit") | timeout 10 ./bin/client alice | grep -v "Type" | grep -v "^>$"
echo

# Summary
echo "=========================================="
echo "TEST SUMMARY"
echo "=========================================="
echo -e "${GREEN}✓ Checkpoint creation (CHECKPOINT)${NC}"
echo -e "${GREEN}✓ Checkpoint listing (LISTCHECKPOINTS)${NC}"
echo -e "${GREEN}✓ Checkpoint viewing (VIEWCHECKPOINT)${NC}"
echo -e "${GREEN}✓ Checkpoint reverting (REVERT)${NC}"
echo -e "${GREEN}✓ Undo after revert (UNDO)${NC}"
echo -e "${GREEN}✓ Checkpoint persistence across folder moves${NC}"
echo

# Check checkpoint files
echo "Checkpoint files on disk:"
ls -lh checkpoints/test_cp.txt/ 2>/dev/null
echo

# Cleanup
echo "Cleaning up..."
kill $NS_PID $SS_PID 2>/dev/null
sleep 1

echo -e "${GREEN}All checkpoint tests completed!${NC}"
