#!/bin/bash

# Part 2: WRITE Functionality (as per spec)
# Tests: WRITE with delimiters, word indexing, concurrent writes

echo "=========================================="
echo "PART 2: WRITE Functionality"
echo "=========================================="

passed=0
failed=0

# Test 2.1: Basic WRITE
echo "Test 2.1: Basic WRITE (Example 4 - first write)"
./bin/client << 'EOF' > /tmp/test21.txt 2>&1
user1
CREATE mouse.txt
WRITE mouse.txt 0
1 Im just a mouse.
ETIRW
READ mouse.txt
exit
EOF

if grep -q "Im just a mouse" /tmp/test21.txt; then
    echo "✓ Basic WRITE works"
    ((passed++))
else
    echo "✗ Basic WRITE failed"
    cat /tmp/test21.txt | grep -A3 "Contents"
    ((failed++))
fi

# Test 2.2: Append sentence (Example 4 - second write)
echo ""
echo "Test 2.2: Append new sentence"
./bin/client << 'EOF' > /tmp/test22.txt 2>&1
user1
WRITE mouse.txt 1
1 I dont like PNS
ETIRW
READ mouse.txt
exit
EOF

if grep -q "I dont like PNS" /tmp/test22.txt; then
    echo "✓ Append sentence works"
    ((passed++))
else
    echo "✗ Append failed"
    cat /tmp/test22.txt | grep -A3 "Contents"
    ((failed++))
fi

# Test 2.3: Insert in middle (Example 4 - third write)
echo ""
echo "Test 2.3: Insert word in middle"
./bin/client << 'EOF' > /tmp/test23.txt 2>&1
user1
WRITE mouse.txt 1
3 T-T
ETIRW
READ mouse.txt
exit
EOF

if grep -q "T-T" /tmp/test23.txt; then
    echo "✓ Insert in middle works"
    ((passed++))
else
    echo "✗ Insert failed"
    cat /tmp/test23.txt | grep -A3 "Contents"
    ((failed++))
fi

# Test 2.4: Multiple insertions in one WRITE (Example 4)
echo ""
echo "Test 2.4: Multiple insertions in single WRITE"
./bin/client << 'EOF' > /tmp/test24.txt 2>&1
user1
WRITE mouse.txt 0
4 deeply mistaken hollow lil gei-fwen
6 pocket-sized
ETIRW
READ mouse.txt
exit
EOF

result=$(cat /tmp/test24.txt)
if echo "$result" | grep -q "deeply" && echo "$result" | grep -q "pocket-sized"; then
    echo "✓ Multiple insertions work"
    ((passed++))
else
    echo "✗ Multiple insertions failed"
    cat /tmp/test24.txt | grep -A3 "Contents"
    ((failed++))
fi

# Test 2.5: Delimiter handling (Example 4 - sentence delimiter)
echo ""
echo "Test 2.5: Delimiter creates new sentence"
./bin/client << 'EOF' > /tmp/test25.txt 2>&1
user1
CREATE delim_test.txt
WRITE delim_test.txt 0
1 Hello. World
ETIRW
READ delim_test.txt
exit
EOF

if grep -q "Hello. World" /tmp/test25.txt; then
    echo "✓ Delimiter handling works"
    ((passed++))
else
    echo "✗ Delimiter handling failed"
    cat /tmp/test25.txt | grep -A3 "Contents"
    ((failed++))
fi

# Test 2.6: Out of range error
echo ""
echo "Test 2.6: Out of range error handling"
./bin/client << 'EOF' > /tmp/test26.txt 2>&1
user1
WRITE mouse.txt 10
1 Should fail
ETIRW
exit
EOF

if grep -qi "error\|out of range\|invalid" /tmp/test26.txt; then
    echo "✓ Out of range error handling works"
    ((passed++))
else
    echo "✗ Error handling failed"
    cat /tmp/test26.txt
    ((failed++))
fi

# Test 2.7: UNDO functionality
echo ""
echo "Test 2.7: UNDO functionality"
./bin/client << 'EOF' > /tmp/test27_before.txt 2>&1
user1
CREATE undo_test.txt
WRITE undo_test.txt 0
1 Original content
ETIRW
READ undo_test.txt
exit
EOF

./bin/client << 'EOF' > /tmp/test27_modify.txt 2>&1
user1
WRITE undo_test.txt 0
2 Modified
ETIRW
exit
EOF

./bin/client << 'EOF' > /tmp/test27_undo.txt 2>&1
user1
UNDO undo_test.txt
READ undo_test.txt
exit
EOF

if grep -q "Original content" /tmp/test27_undo.txt && ! grep -q "Modified" /tmp/test27_undo.txt; then
    echo "✓ UNDO works"
    ((passed++))
else
    echo "✗ UNDO failed"
    cat /tmp/test27_undo.txt | grep -A3 "Contents"
    ((failed++))
fi

echo ""
echo "=========================================="
echo "Part 2 Summary: $passed passed, $failed failed"
echo "=========================================="

exit $failed
