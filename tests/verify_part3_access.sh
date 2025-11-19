#!/bin/bash

# Part 3: Access Control & Advanced Features
# Tests: ADDACCESS, REMACCESS, STREAM, EXEC

echo "=========================================="
echo "PART 3: Access Control & Advanced Features"
echo "=========================================="

passed=0
failed=0

# Test 3.1: ADDACCESS -R (read only)
echo "Test 3.1: ADDACCESS -R (read only)"

# Create reader1 user first
./bin/client << 'EOF' > /dev/null 2>&1
reader1
exit
EOF

./bin/client << 'EOF' > /tmp/test31_setup.txt 2>&1
owner1
CREATE access_test.txt
WRITE access_test.txt 0
1 Test content for access
ETIRW
ADDACCESS -R access_test.txt reader1
exit
EOF

./bin/client << 'EOF' > /tmp/test31_read.txt 2>&1
reader1
READ access_test.txt
exit
EOF

if grep -q "Test content for access" /tmp/test31_read.txt; then
    echo "✓ Read access works"
    ((passed++))
else
    echo "✗ Read access failed"
    ((failed++))
fi

# Test 3.2: ADDACCESS -W (write access)
echo ""
echo "Test 3.2: ADDACCESS -W (write access)"

# Create writer1 user first
./bin/client << 'EOF' > /dev/null 2>&1
writer1
exit
EOF

./bin/client << 'EOF' > /tmp/test32.txt 2>&1
owner1
ADDACCESS -W access_test.txt writer1
exit
EOF

./bin/client << 'EOF' > /tmp/test32_write.txt 2>&1
writer1
WRITE access_test.txt 0
2 writer1 added this
ETIRW
exit
EOF

if ! grep -qi "permission denied\|no access\|error" /tmp/test32_write.txt; then
    echo "✓ Write access works"
    ((passed++))
else
    echo "✗ Write access failed"
    cat /tmp/test32_write.txt
    ((failed++))
fi

# Test 3.3: REMACCESS
echo ""
echo "Test 3.3: REMACCESS"
./bin/client << 'EOF' > /tmp/test33.txt 2>&1
owner1
REMACCESS access_test.txt reader1
exit
EOF

./bin/client << 'EOF' > /tmp/test33_denied.txt 2>&1
reader1
READ access_test.txt
exit
EOF

if grep -qi "permission denied\|no access\|error" /tmp/test33_denied.txt; then
    echo "✓ REMACCESS works"
    ((passed++))
else
    echo "✗ REMACCESS failed (should deny access)"
    cat /tmp/test33_denied.txt
    ((failed++))
fi

# Test 3.4: Owner always has access
echo ""
echo "Test 3.4: Owner permissions"
./bin/client << 'EOF' > /tmp/test34.txt 2>&1
owner1
READ access_test.txt
WRITE access_test.txt 0
1 Owner can always write
ETIRW
READ access_test.txt
DELETE access_test.txt
exit
EOF

if grep -q "Owner can always write" /tmp/test34.txt && grep -qi "deleted" /tmp/test34.txt; then
    echo "✓ Owner permissions work"
    ((passed++))
else
    echo "✗ Owner permissions failed"
    ((failed++))
fi

# Test 3.5: STREAM command
echo ""
echo "Test 3.5: STREAM command"
./bin/client << 'EOF' > /tmp/test35.txt 2>&1
user1
CREATE stream_test.txt
WRITE stream_test.txt 0
1 Word1 Word2 Word3
ETIRW
STREAM stream_test.txt
exit
EOF

if grep -q "Word1\|Word2\|Word3" /tmp/test35.txt; then
    echo "✓ STREAM works"
    ((passed++))
else
    echo "✗ STREAM failed"
    ((failed++))
fi

# Test 3.6: EXEC command
echo ""
echo "Test 3.6: EXEC command"
./bin/client << 'EOF' > /tmp/test36.txt 2>&1
user1
CREATE exec_test.txt
WRITE exec_test.txt 0
1 echo Hello from EXEC
ETIRW
EXEC exec_test.txt
exit
EOF

if grep -q "Hello from EXEC" /tmp/test36.txt; then
    echo "✓ EXEC works"
    ((passed++))
else
    echo "✗ EXEC failed"
    cat /tmp/test36.txt
    ((failed++))
fi

echo ""
echo "=========================================="
echo "Part 3 Summary: $passed passed, $failed failed"
echo "=========================================="

exit $failed
