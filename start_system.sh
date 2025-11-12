#!/bin/bash
# Quick Start Guide - Distributed File System
# Run this script to start the entire system with one command

set -e

echo "======================================================================"
echo "Distributed File System - Quick Start"
echo "======================================================================"
echo ""

# Colors for output
GREEN='\033[0;32m'
BLUE='\033[0;34m'
RED='\033[0;31m'
NC='\033[0m' # No Color

# Step 1: Clean build
echo -e "${BLUE}Step 1: Building all components...${NC}"
make clean > /dev/null 2>&1
make

if [ $? -eq 0 ]; then
    echo -e "${GREEN}✓ Build successful${NC}"
else
    echo -e "${RED}✗ Build failed${NC}"
    exit 1
fi
echo ""

# Step 2: Clean old data
echo -e "${BLUE}Step 2: Cleaning old data...${NC}"
pkill -f nameserver 2>/dev/null || true
pkill -f storageserver 2>/dev/null || true
rm -f metadata.json
rm -f data/*.txt 2>/dev/null || true
mkdir -p data
echo -e "${GREEN}✓ Cleaned up${NC}"
echo ""

# Step 3: Start NameServer
echo -e "${BLUE}Step 3: Starting NameServer on port 8000...${NC}"
./bin/nameserver 8000 > /tmp/nameserver.log 2>&1 &
NS_PID=$!
sleep 1

if ps -p $NS_PID > /dev/null; then
    echo -e "${GREEN}✓ NameServer running (PID: $NS_PID)${NC}"
else
    echo -e "${RED}✗ NameServer failed to start${NC}"
    cat /tmp/nameserver.log
    exit 1
fi
echo ""

# Step 4: Start StorageServer
echo -e "${BLUE}Step 4: Starting StorageServer on port 9000...${NC}"
./bin/storageserver storage1 127.0.0.1 9000 127.0.0.1 8000 > /tmp/storageserver.log 2>&1 &
SS_PID=$!
sleep 1

if ps -p $SS_PID > /dev/null; then
    echo -e "${GREEN}✓ StorageServer running (PID: $SS_PID)${NC}"
else
    echo -e "${RED}✗ StorageServer failed to start${NC}"
    cat /tmp/storageserver.log
    exit 1
fi
echo ""

# Step 5: Verify connection
echo -e "${BLUE}Step 5: Verifying system...${NC}"
sleep 2

# Test with LIST command
result=$(echo -e "LIST\nexit" | timeout 3 ./bin/client alice 2>&1 || true)
if echo "$result" | grep -q "alice"; then
    echo -e "${GREEN}✓ System operational${NC}"
else
    echo -e "${RED}✗ System verification failed${NC}"
    echo "$result"
    exit 1
fi
echo ""

# Success!
echo "======================================================================"
echo -e "${GREEN}✓✓✓ System is ready! ✓✓✓${NC}"
echo "======================================================================"
echo ""
echo "Available users: alice, bob, charlie, carol, OwnerA, UserB, UserC"
echo ""
echo "To connect as a user:"
echo "  ./bin/client <username>"
echo ""
echo "Examples:"
echo "  ./bin/client alice"
echo "  ./bin/client OwnerA"
echo ""
echo "Available commands (type 'help' in client):"
echo "  - LIST                           # List all users"
echo "  - VIEW [-a|-l]                   # View files"
echo "  - CREATE <filename>              # Create file"
echo "  - READ <filename>                # Read file"
echo "  - WRITE <filename> <sent_id>     # Edit file"
echo "  - INFO <filename>                # File metadata"
echo "  - DELETE <filename>              # Delete file"
echo "  - UNDO <filename>                # Undo last change"
echo "  - ADDACCESS -R|-W <file> <user>  # Grant permissions"
echo "  - REMACCESS <file> <user>        # Revoke permissions"
echo "  - STREAM <filename>              # Stream word-by-word"
echo "  - EXEC <filename>                # Execute as shell commands"
echo ""
echo "To run comprehensive tests:"
echo "  ./test_all_comprehensive.sh"
echo ""
echo "To stop servers:"
echo "  pkill -f nameserver"
echo "  pkill -f storageserver"
echo ""
echo "Logs:"
echo "  NameServer:     /tmp/nameserver.log"
echo "  StorageServer:  /tmp/storageserver.log"
echo "======================================================================"
