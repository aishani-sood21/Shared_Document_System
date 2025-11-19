#!/bin/bash

# Part 4: Bonus Features
# Tests: Folders, Checkpoints, Request Access, Fault Tolerance

echo "=========================================="
echo "PART 4: Bonus Features"
echo "=========================================="

passed=0
failed=0

# Test 4.1: CREATEFOLDER
echo "Test 4.1: CREATEFOLDER"
./bin/client << 'EOF' > /tmp/test41.txt 2>&1
user1
CREATEFOLDER projects
exit
EOF

if grep -qi "created\|success" /tmp/test41.txt; then
    echo "✓ CREATEFOLDER works"
    ((passed++))
else
    echo "✗ CREATEFOLDER not implemented or failed"
    ((failed++))
fi

# Test 4.2: MOVE file to folder
echo ""
echo "Test 4.2: MOVE file to folder"
./bin/client << 'EOF' > /tmp/test42.txt 2>&1
user1
CREATE moveme.txt
MOVE moveme.txt projects
exit
EOF

if grep -qi "moved\|success" /tmp/test42.txt; then
    echo "✓ MOVE works"
    ((passed++))
else
    echo "✗ MOVE not implemented or failed"
    ((failed++))
fi

# Test 4.3: VIEWFOLDER
echo ""
echo "Test 4.3: VIEWFOLDER"
./bin/client << 'EOF' > /tmp/test43.txt 2>&1
user1
VIEWFOLDER projects
exit
EOF

if grep -q "moveme.txt\|Files:" /tmp/test43.txt; then
    echo "✓ VIEWFOLDER works"
    ((passed++))
else
    echo "✗ VIEWFOLDER not implemented or failed"
    ((failed++))
fi

# Test 4.4: CHECKPOINT
echo ""
echo "Test 4.4: CHECKPOINT"
./bin/client << 'EOF' > /tmp/test44.txt 2>&1
user1
CREATE checkpoint_test.txt
WRITE checkpoint_test.txt 0
1 Version 1 content
ETIRW
CHECKPOINT checkpoint_test.txt v1
exit
EOF

if grep -qi "checkpoint.*created\|success" /tmp/test44.txt; then
    echo "✓ CHECKPOINT works"
    ((passed++))
else
    echo "✗ CHECKPOINT not implemented or failed"
    ((failed++))
fi

# Test 4.5: LISTCHECKPOINTS
echo ""
echo "Test 4.5: LISTCHECKPOINTS"
./bin/client << 'EOF' > /tmp/test45.txt 2>&1
user1
LISTCHECKPOINTS checkpoint_test.txt
exit
EOF

if grep -q "v1\|Checkpoint" /tmp/test45.txt; then
    echo "✓ LISTCHECKPOINTS works"
    ((passed++))
else
    echo "✗ LISTCHECKPOINTS not implemented or failed"
    ((failed++))
fi

# Test 4.6: VIEWCHECKPOINT
echo ""
echo "Test 4.6: VIEWCHECKPOINT"
./bin/client << 'EOF' > /tmp/test46.txt 2>&1
user1
VIEWCHECKPOINT checkpoint_test.txt v1
exit
EOF

if grep -q "Version 1 content" /tmp/test46.txt; then
    echo "✓ VIEWCHECKPOINT works"
    ((passed++))
else
    echo "✗ VIEWCHECKPOINT not implemented or failed"
    ((failed++))
fi

# Test 4.7: REVERT
echo ""
echo "Test 4.7: REVERT to checkpoint"
./bin/client << 'EOF' > /tmp/test47_setup.txt 2>&1
user1
WRITE checkpoint_test.txt 0
2 Modified content
ETIRW
exit
EOF

./bin/client << 'EOF' > /tmp/test47.txt 2>&1
user1
REVERT checkpoint_test.txt v1
READ checkpoint_test.txt
exit
EOF

if grep -q "Version 1 content" /tmp/test47.txt && ! grep -q "Modified content" /tmp/test47.txt; then
    echo "✓ REVERT works"
    ((passed++))
else
    echo "✗ REVERT not implemented or failed"
    ((failed++))
fi

# Test 4.8: REQUESTACCESS
echo ""
echo "Test 4.8: REQUESTACCESS"
./bin/client << 'EOF' > /tmp/test48.txt 2>&1
requester1
REQUESTACCESS -R stream_test.txt
exit
EOF

if grep -qi "request.*sent\|success" /tmp/test48.txt; then
    echo "✓ REQUESTACCESS works"
    ((passed++))
else
    echo "✗ REQUESTACCESS not implemented or failed"
    ((failed++))
fi

# Test 4.9: VIEWREQUESTS
echo ""
echo "Test 4.9: VIEWREQUESTS"
./bin/client << 'EOF' > /tmp/test49.txt 2>&1
user1
VIEWREQUESTS
exit
EOF

if grep -qi "request\|pending" /tmp/test49.txt || grep -q "requester1" /tmp/test49.txt; then
    echo "✓ VIEWREQUESTS works"
    ((passed++))
else
    echo "✗ VIEWREQUESTS not implemented or failed"
    ((failed++))
fi

# Test 4.10: APPROVEREQUEST
echo ""
echo "Test 4.10: APPROVEREQUEST"
./bin/client << 'EOF' > /tmp/test410.txt 2>&1
user1
APPROVEREQUEST requester1 stream_test.txt
exit
EOF

if grep -qi "approved\|granted\|success" /tmp/test410.txt; then
    echo "✓ APPROVEREQUEST works"
    ((passed++))
else
    echo "✗ APPROVEREQUEST not implemented or failed"
    ((failed++))
fi

echo ""
echo "=========================================="
echo "Part 4 Summary: $passed passed, $failed failed"
echo "=========================================="
echo "Note: Bonus features are optional, so failures here don't affect core functionality"
echo "=========================================="

exit 0  # Don't fail on bonus features
