#!/bin/bash

# Part 1: Basic File Operations (CREATE, READ, DELETE, LIST)
# Tests: CREATE, READ, DELETE, VIEW, LIST commands

echo "=========================================="
echo "PART 1: Basic File Operations"
echo "=========================================="

passed=0
failed=0

# Test 1.1: CREATE file
echo "Test 1.1: CREATE file"
result=$(./bin/client << 'EOF' 2>&1
user1
CREATE test1.txt
exit
EOF
)

if echo "$result" | grep -qi "created successfully"; then
    echo "✓ CREATE works"
    ((passed++))
else
    echo "✗ CREATE failed"
    echo "$result"
    ((failed++))
fi

# Test 1.2: READ empty file
echo ""
echo "Test 1.2: READ file"
result=$(./bin/client << 'EOF' 2>&1
user1
READ test1.txt
exit
EOF
)

if echo "$result" | grep -qi "Contents of"; then
    echo "✓ READ works"
    ((passed++))
else
    echo "✗ READ failed"
    echo "$result"
    ((failed++))
fi

# Test 1.3: VIEW files
echo ""
echo "Test 1.3: VIEW files"
result=$(./bin/client << 'EOF' 2>&1
user1
VIEW
exit
EOF
)

if echo "$result" | grep -q "test1.txt"; then
    echo "✓ VIEW works"
    ((passed++))
else
    echo "✗ VIEW failed"
    echo "$result"
    ((failed++))
fi

# Test 1.4: VIEW -a (all files)
echo ""
echo "Test 1.4: VIEW -a (all files)"
result=$(./bin/client << 'EOF' 2>&1
user1
VIEW -a
exit
EOF
)

if echo "$result" | grep -qi "files"; then
    echo "✓ VIEW -a works"
    ((passed++))
else
    echo "✗ VIEW -a failed"
    ((failed++))
fi

# Test 1.5: VIEW -l (with details)
echo ""
echo "Test 1.5: VIEW -l (with details)"
result=$(./bin/client << 'EOF' 2>&1
user1
VIEW -l
exit
EOF
)

if echo "$result" | grep -qi "Owner\|Words\|Chars"; then
    echo "✓ VIEW -l works"
    ((passed++))
else
    echo "✗ VIEW -l failed"
    ((failed++))
fi

# Test 1.6: INFO command
echo ""
echo "Test 1.6: INFO command"
result=$(./bin/client << 'EOF' 2>&1
user1
INFO test1.txt
exit
EOF
)

if echo "$result" | grep -qi "File:\|Owner:\|Size:"; then
    echo "✓ INFO works"
    ((passed++))
else
    echo "✗ INFO failed"
    ((failed++))
fi

# Test 1.7: LIST users
echo ""
echo "Test 1.7: LIST users"
result=$(./bin/client << 'EOF' 2>&1
user1
LIST
exit
EOF
)

if echo "$result" | grep -qi "user"; then
    echo "✓ LIST works"
    ((passed++))
else
    echo "✗ LIST failed"
    ((failed++))
fi

# Test 1.8: DELETE file
echo ""
echo "Test 1.8: DELETE file"
result=$(./bin/client << 'EOF' 2>&1
user1
DELETE test1.txt
VIEW
exit
EOF
)

if echo "$result" | grep -qi "deleted successfully"; then
    echo "✓ DELETE works"
    ((passed++))
else
    echo "✗ DELETE failed"
    ((failed++))
fi

echo ""
echo "=========================================="
echo "Part 1 Summary: $passed passed, $failed failed"
echo "=========================================="

exit $failed
