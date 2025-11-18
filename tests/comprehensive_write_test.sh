#!/bin/bash

echo "==============================================================================="
echo "                COMPREHENSIVE WRITE FUNCTIONALITY TEST"
echo "==============================================================================="
echo ""

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

passed=0
failed=0
test_num=0

# Test 1: Create basic sentence
echo "=========================================="
echo "TEST 1: Create basic sentence"
echo "=========================================="
((test_num++))

./bin/client << 'EOF' > /tmp/test1_output.txt 2>&1
test1user
CREATE mouse.txt
WRITE mouse.txt 0
1 Im just a mouse.
ETIRW
READ mouse.txt
exit
EOF

result=$(grep -A2 "Contents of 'mouse.txt'" /tmp/test1_output.txt | tail -1)
expected="Im just a mouse."

if echo "$result" | grep -q "$expected"; then
    echo -e "${GREEN}✓ PASS${NC}: Created '$expected'"
    ((passed++))
else
    echo -e "${RED}✗ FAIL${NC}"
    echo "Expected to contain: $expected"
    echo "Got: $result"
    ((failed++))
fi
echo ""

# Test 2: Append new sentence
echo "=========================================="
echo "TEST 2: Append new sentence"
echo "=========================================="
((test_num++))

./bin/client << 'EOF' > /tmp/test2_output.txt 2>&1
test2user
CREATE file2.txt
WRITE file2.txt 0
1 Im just a mouse.
ETIRW
WRITE file2.txt 1
1 I dont like PNS
ETIRW
READ file2.txt
exit
EOF

result=$(grep -A2 "Contents of 'file2.txt'" /tmp/test2_output.txt | tail -1)
expected1="Im just a mouse"
expected2="I dont like PNS"

if echo "$result" | grep -q "$expected1" && echo "$result" | grep -q "$expected2"; then
    echo -e "${GREEN}✓ PASS${NC}: Contains both sentences"
    echo "Result: $result"
    ((passed++))
else
    echo -e "${RED}✗ FAIL${NC}"
    echo "Expected to contain: $expected1 and $expected2"
    echo "Got: $result"
    ((failed++))
fi
echo ""

# Test 3: Insert in middle
echo "=========================================="
echo "TEST 3: Insert T-T in middle"
echo "=========================================="
((test_num++))

./bin/client << 'EOF' > /tmp/test3_output.txt 2>&1
test3user
CREATE file3.txt
WRITE file3.txt 0
1 Im just a mouse.
ETIRW
WRITE file3.txt 1
1 I dont like PNS
ETIRW
WRITE file3.txt 1
4 T-T
ETIRW
READ file3.txt
exit
EOF

result=$(grep -A2 "Contents of 'file3.txt'" /tmp/test3_output.txt | tail -1)
expected="I dont like T-T PNS"

if echo "$result" | grep -q "T-T PNS"; then
    echo -e "${GREEN}✓ PASS${NC}: T-T inserted correctly"
    echo "Result: $result"
    ((passed++))
else
    echo -e "${RED}✗ FAIL${NC}"
    echo "Expected to contain: $expected"
    echo "Got: $result"
    ((failed++))
fi
echo ""

# Test 4: Multiple insertions in one session
echo "=========================================="
echo "TEST 4: Multiple insertions (deeply mistaken...)"
echo "=========================================="
((test_num++))

./bin/client << 'EOF' > /tmp/test4_output.txt 2>&1
test4user
CREATE file4.txt
WRITE file4.txt 0
1 Im just a mouse.
ETIRW
WRITE file4.txt 0
4 deeply mistaken hollow lil gei-fwen
6 pocket-sized
ETIRW
READ file4.txt
exit
EOF

result=$(grep -A2 "Contents of 'file4.txt'" /tmp/test4_output.txt | tail -1)

if echo "$result" | grep -q "deeply mistaken" && echo "$result" | grep -q "pocket-sized" && echo "$result" | grep -q "mouse"; then
    echo -e "${GREEN}✓ PASS${NC}: Multiple insertions work"
    echo "Result: $result"
    ((passed++))
else
    echo -e "${RED}✗ FAIL${NC}"
    echo "Expected to contain: deeply mistaken, pocket-sized, and mouse"
    echo "Got: $result"
    ((failed++))
fi
echo ""

# Test 5: Delimiter test - creates new sentences
echo "=========================================="
echo "TEST 5: Delimiter creates new sentences"
echo "=========================================="
((test_num++))

./bin/client << 'EOF' > /tmp/test5_output.txt 2>&1
test5user
CREATE file5.txt
WRITE file5.txt 0
1 Hello. World
ETIRW
READ file5.txt
exit
EOF

result=$(grep -A2 "Contents of 'file5.txt'" /tmp/test5_output.txt | tail -1)

if echo "$result" | grep -q "Hello" && echo "$result" | grep -q "World"; then
    echo -e "${GREEN}✓ PASS${NC}: Delimiter handling works"
    echo "Result: $result"
    ((passed++))
else
    echo -e "${RED}✗ FAIL${NC}"
    echo "Expected to contain: Hello and World"
    echo "Got: $result"
    ((failed++))
fi
echo ""

# Test 6: Multiple delimiters (! ? .)
echo "=========================================="
echo "TEST 6: Multiple different delimiters"
echo "=========================================="
((test_num++))

./bin/client << 'EOF' > /tmp/test6_output.txt 2>&1
test6user
CREATE file6.txt
WRITE file6.txt 0
1 Hello! How are you? I am fine.
ETIRW
READ file6.txt
exit
EOF

result=$(grep -A2 "Contents of 'file6.txt'" /tmp/test6_output.txt | tail -1)

if echo "$result" | grep -q "Hello" && echo "$result" | grep -q "How" && echo "$result" | grep -q "fine"; then
    echo -e "${GREEN}✓ PASS${NC}: Multiple delimiters work"
    echo "Result: $result"
    ((passed++))
else
    echo -e "${RED}✗ FAIL${NC}"
    echo "Expected to contain: Hello, How, and fine"
    echo "Got: $result"
    ((failed++))
fi
echo ""

# Test 7: Abbreviation with period (e.g.)
echo "=========================================="
echo "TEST 7: Abbreviation with period (e.g.)"
echo "=========================================="
((test_num++))

./bin/client << 'EOF' > /tmp/test7_output.txt 2>&1
test7user
CREATE file7.txt
WRITE file7.txt 0
1 This is e.g. an example
ETIRW
READ file7.txt
exit
EOF

result=$(grep -A2 "Contents of 'file7.txt'" /tmp/test7_output.txt | tail -1)

if echo "$result" | grep -q "This" && echo "$result" | grep -q "e" && echo "$result" | grep -q "example"; then
    echo -e "${GREEN}✓ PASS${NC}: Abbreviation creates multiple sentences (as expected)"
    echo "Result: $result"
    ((passed++))
else
    echo -e "${RED}✗ FAIL${NC}"
    echo "Expected to contain: This, e, and example"
    echo "Got: $result"
    ((failed++))
fi
echo ""

# Test 8: Prepend to sentence
echo "=========================================="
echo "TEST 8: Prepend to sentence (insert at position 1)"
echo "=========================================="
((test_num++))

./bin/client << 'EOF' > /tmp/test8_output.txt 2>&1
test8user
CREATE file8.txt
WRITE file8.txt 0
1 I like cats
ETIRW
WRITE file8.txt 0
1 Actually
ETIRW
READ file8.txt
exit
EOF

result=$(grep -A2 "Contents of 'file8.txt'" /tmp/test8_output.txt | tail -1)

if echo "$result" | grep -q "Actually I like cats"; then
    echo -e "${GREEN}✓ PASS${NC}: Prepend works"
    echo "Result: $result"
    ((passed++))
else
    echo -e "${RED}✗ FAIL${NC}"
    echo "Expected: Actually I like cats"
    echo "Got: $result"
    ((failed++))
fi
echo ""

# Test 9: Special characters
echo "=========================================="
echo "TEST 9: Special characters"
echo "=========================================="
((test_num++))

./bin/client << 'EOF' > /tmp/test9_output.txt 2>&1
test9user
CREATE file9.txt
WRITE file9.txt 0
1 Hello@World #Test
ETIRW
READ file9.txt
exit
EOF

result=$(grep -A2 "Contents of 'file9.txt'" /tmp/test9_output.txt | tail -1)

if echo "$result" | grep -q "Hello@World" && echo "$result" | grep -q "#Test"; then
    echo -e "${GREEN}✓ PASS${NC}: Special characters work"
    echo "Result: $result"
    ((passed++))
else
    echo -e "${RED}✗ FAIL${NC}"
    echo "Expected to contain: Hello@World and #Test"
    echo "Got: $result"
    ((failed++))
fi
echo ""

# Test 10: Insert at end extends sentence
echo "=========================================="
echo "TEST 10: Insert at end extends sentence"
echo "=========================================="
((test_num++))

./bin/client << 'EOF' > /tmp/test10_output.txt 2>&1
test10user
CREATE file10.txt
WRITE file10.txt 0
1 First
ETIRW
WRITE file10.txt 0
2 Second Third
ETIRW
READ file10.txt
exit
EOF

result=$(grep -A2 "Contents of 'file10.txt'" /tmp/test10_output.txt | tail -1)

if echo "$result" | grep -q "First Second Third"; then
    echo -e "${GREEN}✓ PASS${NC}: Insert at end works"
    echo "Result: $result"
    ((passed++))
else
    echo -e "${RED}✗ FAIL${NC}"
    echo "Expected: First Second Third"
    echo "Got: $result"
    ((failed++))
fi
echo ""

# Summary
echo "==============================================================================="
echo "                          TEST SUMMARY"
echo "==============================================================================="
echo -e "${GREEN}Passed: $passed${NC}"
echo -e "${RED}Failed: $failed${NC}"
echo "Total:  $((passed + failed))"
echo ""

if [ $failed -eq 0 ]; then
    echo -e "${GREEN}✓✓✓ ALL TESTS PASSED! ✓✓✓${NC}"
    exit 0
else
    echo -e "${YELLOW}⚠ Some tests failed. Check output above for details.${NC}"
    exit 1
fi
