#!/bin/bash
# Comprehensive test script for Docs++ system

PYTHONPATH="/home/anagha/Documents/OSN/OSN COURSE PROJECT/course-project-the-context-switchers"
export PYTHONPATH
cd "/home/anagha/Documents/OSN/OSN COURSE PROJECT/course-project-the-context-switchers"

echo "========== Test 1: CREATE file =========="
python3 -m src.client alice CREATE report.txt

echo ""
echo "========== Test 2: LIST users =========="
python3 -m src.client alice LIST

echo ""
echo "========== Test 3: VIEW files =========="
python3 -m src.client alice VIEW

echo ""
echo "========== Test 4: WRITE to file (create content) =========="
python3 -m src.client alice WRITE report.txt 0 <<EOF
0 This
1 is
2 a
3 test.
4 It
5 works!
ETIRW
EOF

echo ""
echo "========== Test 5: READ file =========="
python3 -m src.client alice READ report.txt

echo ""
echo "========== Test 6: VIEW -l (detailed listing) =========="
python3 -m src.client alice VIEW -l

echo ""
echo "========== Test 7: INFO =========="
python3 -m src.client alice INFO report.txt

echo ""
echo "========== Test 8: ADDACCESS (grant read to bob) =========="
python3 -m src.client alice ADDACCESS -R report.txt bob

echo ""
echo "========== Test 9: Bob VIEW files =========="
python3 -m src.client bob VIEW

echo ""
echo "========== Test 10: Bob READ file =========="
python3 -m src.client bob READ report.txt

echo ""
echo "========== Test 11: STREAM file =========="
python3 -m src.client alice STREAM report.txt

echo ""
echo "========== Test 12: UNDO last change =========="
python3 -m src.client alice UNDO report.txt

echo ""
echo "========== Test 13: READ after UNDO =========="
python3 -m src.client alice READ report.txt

echo ""
echo "========== Test 14: CREATE executable file =========="
python3 -m src.client alice CREATE script.sh
python3 -m src.client alice WRITE script.sh 0 <<EOF
0 echo
1 "Hello
2 from
3 script"
ETIRW
EOF

echo ""
echo "========== Test 15: EXEC file =========="
python3 -m src.client alice EXEC script.sh

echo ""
echo "========== Test 16: DELETE file =========="
python3 -m src.client alice DELETE script.sh

echo ""
echo "========== Test 17: VIEW after DELETE =========="
python3 -m src.client alice VIEW

echo ""
echo "========== All tests completed! =========="
