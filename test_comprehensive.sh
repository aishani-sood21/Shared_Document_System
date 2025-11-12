#!/bin/bash
# Comprehensive test script for all specified test cases

PYTHONPATH="/home/anagha/Documents/OSN/OSN COURSE PROJECT/course-project-the-context-switchers"
export PYTHONPATH
cd "/home/anagha/Documents/OSN/OSN COURSE PROJECT/course-project-the-context-switchers"

CLIENT="python3 -m src.client"

echo "============================================================"
echo "1. FILE STRUCTURE AND PARSING TESTS"
echo "============================================================"

echo ""
echo "Test 1.1: Simple Sentences"
$CLIENT alice CREATE test1.txt
$CLIENT alice WRITE test1.txt 0 <<EOF
0 Hello
1 world.
2 This
3 is
4 test
5 1!
ETIRW
EOF
echo "Reading test1.txt:"
$CLIENT alice READ test1.txt
echo ""

echo "Test 1.2: Edge Case - Mid-Word Delimiter (e.g.)"
$CLIENT alice CREATE test2.txt
$CLIENT alice WRITE test2.txt 0 <<EOF
0 This
1 is
2 e.g.
3 a
4 test.
ETIRW
EOF
echo "Reading test2.txt (expect 3 sentences internally):"
$CLIENT alice READ test2.txt
echo ""

echo "Test 1.3: Edge Case - No Space After Delimiter"
$CLIENT alice CREATE test3.txt
$CLIENT alice WRITE test3.txt 0 <<EOF
0 Word!AnotherWord?
ETIRW
EOF
echo "Reading test3.txt (expect 2 sentences):"
$CLIENT alice READ test3.txt
echo ""

echo "============================================================"
echo "2. BASIC CRUD AND INFO TESTS"
echo "============================================================"

echo ""
echo "Test 2.1: CREATE & READ"
$CLIENT alice CREATE fileA.txt
echo "Reading empty fileA:"
$CLIENT alice READ fileA.txt
echo "(Should be empty)"
echo ""

echo "Test 2.2: INFO & DELETE"
$CLIENT alice CREATE fileD.txt
echo "INFO for fileD:"
$CLIENT alice INFO fileD.txt
echo "Deleting fileD:"
$CLIENT alice DELETE fileD.txt
echo ""

echo "Test 2.3: VIEW Flags"
echo "VIEW (alice):"
$CLIENT alice VIEW
echo ""
echo "VIEW -a (alice - all files):"
$CLIENT alice VIEW -a
echo ""
echo "VIEW -al (alice - all files with details):"
$CLIENT alice VIEW -al
echo ""

echo "============================================================"
echo "3. WRITE, CONCURRENCY, AND CONSISTENCY TESTS"
echo "============================================================"

echo ""
echo "Test 3.1: Sentence Lock - Sequential"
$CLIENT alice CREATE file_conc.txt
$CLIENT alice WRITE file_conc.txt 0 <<EOF
0 Sentence
1 one.
2 Sentence
3 two.
ETIRW
EOF
echo "Initial content:"
$CLIENT alice READ file_conc.txt
echo ""

echo "Test 3.2: Word Update"
$CLIENT alice WRITE file_conc.txt 0 <<EOF
1 new_word.
ETIRW
EOF
echo "After word update (word 1 in sentence 0):"
$CLIENT alice READ file_conc.txt
echo ""

echo "============================================================"
echo "4. UNDO AND HISTORY TESTS"
echo "============================================================"

echo ""
echo "Test 4.1: Basic Undo"
$CLIENT alice CREATE file_undo.txt
$CLIENT alice WRITE file_undo.txt 0 <<EOF
0 Original
1 content.
ETIRW
EOF
echo "Original:"
$CLIENT alice READ file_undo.txt
$CLIENT alice WRITE file_undo.txt 0 <<EOF
1 modified.
ETIRW
EOF
echo "After modification:"
$CLIENT alice READ file_undo.txt
$CLIENT alice UNDO file_undo.txt
echo "After UNDO:"
$CLIENT alice READ file_undo.txt
echo ""

echo "Test 4.2: Cross-User Undo"
$CLIENT alice ADDACCESS -W file_undo.txt bob
$CLIENT alice WRITE file_undo.txt 0 <<EOF
0 Changed
1 by
2 alice.
ETIRW
EOF
echo "After alice's change:"
$CLIENT alice READ file_undo.txt
echo "Bob doing UNDO:"
$CLIENT bob UNDO file_undo.txt
echo "After bob's UNDO:"
$CLIENT bob READ file_undo.txt
echo ""

echo "============================================================"
echo "5. ACCESS CONTROL TESTS"
echo "============================================================"

echo ""
echo "Test 5.1: ADD Read Access and Check"
$CLIENT alice CREATE file_access.txt
$CLIENT alice WRITE file_access.txt 0 <<EOF
0 Secret
1 data.
ETIRW
EOF
echo "Adding read access for bob:"
$CLIENT alice ADDACCESS -R file_access.txt bob
echo "Bob reading file:"
$CLIENT bob READ file_access.txt
echo ""

echo "Test 5.2: Write Denial (bob has only read access)"
echo "Bob attempting to write (should fail):"
$CLIENT bob WRITE file_access.txt 0 <<EOF
0 Hacked!
ETIRW
EOF 2>&1 | head -n 3
echo ""

echo "Test 5.3: ADD Write Access and Check"
echo "Adding write access for bob:"
$CLIENT alice ADDACCESS -W file_access.txt bob
echo "Bob writing to file:"
$CLIENT bob WRITE file_access.txt 0 <<EOF
0 Bob
1 was
2 here.
ETIRW
EOF
echo "Content after bob's write:"
$CLIENT bob READ file_access.txt
echo ""

echo "Test 5.4: REMOVE Access and Check"
echo "Removing bob's access:"
$CLIENT alice REMACCESS file_access.txt bob
echo "Bob attempting to read (should fail):"
$CLIENT bob READ file_access.txt 2>&1 | head -n 2
echo ""

echo "============================================================"
echo "6. STREAMING AND EXECUTABLE TESTS"
echo "============================================================"

echo ""
echo "Test 6.1: STREAM Success"
$CLIENT alice CREATE file_stream.txt
$CLIENT alice WRITE file_stream.txt 0 <<EOF
0 Streaming
1 test
2 with
3 delay.
ETIRW
EOF
echo "Streaming file_stream.txt (0.1s delay between words):"
$CLIENT alice STREAM file_stream.txt
echo ""

echo "Test 6.2: EXEC Success"
$CLIENT alice CREATE file_exec.sh
$CLIENT alice WRITE file_exec.sh 0 <<EOF
0 echo
1 "Hello
2 from
3 script"
ETIRW
EOF
echo "Executing file_exec.sh:"
$CLIENT alice EXEC file_exec.sh
echo ""

echo "Test 6.3: EXEC Access Denial"
$CLIENT alice CREATE file_exec_private.sh
$CLIENT alice WRITE file_exec_private.sh 0 <<EOF
0 echo
1 "Private"
ETIRW
EOF
echo "Bob attempting to execute without access (should fail):"
$CLIENT bob EXEC file_exec_private.sh 2>&1 | head -n 2
echo ""

echo "============================================================"
echo "ALL TESTS COMPLETED!"
echo "============================================================"
