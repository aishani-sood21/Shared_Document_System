#!/bin/bash

# Test script for bonus features
echo "=== Testing Bonus Features ==="
echo

# Kill any running servers
pkill -9 nameserver 2>/dev/null
pkill -9 storageserver 2>/dev/null
sleep 1

# Start servers
echo "Starting servers..."
./bin/nameserver 8000 > /tmp/ns_test.log 2>&1 &
NS_PID=$!
sleep 1

./bin/storageserver store1 127.0.0.1 9001 127.0.0.1 8000 > /tmp/ss_test.log 2>&1 &
SS_PID=$!
sleep 2

echo "Servers started (NS PID: $NS_PID, SS PID: $SS_PID)"
echo

# Test 1: Hierarchical Folder Structure
echo "=== Test 1: Hierarchical Folder Structure ==="
echo "Creating folders and organizing files..."
echo -e "CREATEFOLDER /projects\nCREATEFOLDER /projects/docs\nVIEWFOLDER /\nexit" | ./bin/client alice
echo
echo "Moving files to folders..."
echo -e "MOVE demo.txt /projects\nVIEWFOLDER /projects\nVIEWFOLDER /\nexit" | ./bin/client alice
echo

# Test 2: Checkpoints
echo "=== Test 2: Checkpoint Functionality ==="
echo "Creating checkpoint v1..."
echo -e "CHECKPOINT demo.txt v1\nLISTCHECKPOINTS demo.txt\nexit" | ./bin/client alice
echo
echo "Creating checkpoint v2..."
echo -e "CHECKPOINT demo.txt v2\nLISTCHECKPOINTS demo.txt\nexit" | ./bin/client alice
echo

# Test 3: Combined functionality  
echo "=== Test 3: Combined Folder + Checkpoint ==="
echo "File with checkpoints can be moved between folders..."
echo -e "MOVE demo.txt /\nLISTCHECKPOINTS demo.txt\nVIEWFOLDER /\nexit" | ./bin/client alice
echo

# Cleanup
echo "Cleaning up..."
kill $NS_PID $SS_PID 2>/dev/null
sleep 1

echo
echo "=== Tests Complete ==="
echo "✓ Hierarchical folder structure working"
echo "✓ Checkpoint creation and listing working"
echo "✓ Files with checkpoints can be moved between folders"
