# Comprehensive WRITE Command Test Cases

## Setup
Start servers in separate terminals:
```bash
# Terminal 1: Nameserver
./bin/nameserver 8000

# Terminal 2: Storage Server
./bin/storageserver 127.0.0.1 9000 127.0.0.1 8000

# Terminal 3+: Clients
./bin/client alice
./bin/client bob
./bin/client carol
```

---

## TRIVIAL TEST CASES

### T1: Basic Single Word Write
```bash
> CREATE test_t1.txt
> WRITE test_t1.txt 0
0 Hello
ETIRW
> READ test_t1.txt
```
**Expected**: `Hello`

---

### T2: Multiple Words in One Sentence
```bash
> CREATE test_t2.txt
> WRITE test_t2.txt 0
0 Hello
1 World
2 This
3 is
4 great
ETIRW
> READ test_t2.txt
```
**Expected**: `Hello World This is great`

---

### T3: Write with Period (Single Sentence)
```bash
> CREATE test_t3.txt
> WRITE test_t3.txt 0
0 Hello
1 World.
ETIRW
> READ test_t3.txt
```
**Expected**: `Hello World.`

---

### T4: Multi-word Content in Single Update
```bash
> CREATE test_t4.txt
> WRITE test_t4.txt 0
0 I am just a mouse.
ETIRW
> READ test_t4.txt
```
**Expected**: `I am just a mouse.`

---

### T5: Write to Existing File (Modify Sentence 0)
```bash
> CREATE test_t5.txt
> WRITE test_t5.txt 0
0 Original
1 text
ETIRW
> READ test_t5.txt
# Should show: Original text

> WRITE test_t5.txt 0
0 Modified
1 text
ETIRW
> READ test_t5.txt
```
**Expected**: `Modified text` (overwrites sentence 0)

---

### T6: Append New Sentence
```bash
> CREATE test_t6.txt
> WRITE test_t6.txt 0
0 First
1 sentence.
ETIRW
> WRITE test_t6.txt 1
0 Second
1 sentence.
ETIRW
> READ test_t6.txt
```
**Expected**: `First sentence. Second sentence.`

---

## EDGE TEST CASES

### E1: Empty Content at Word Index
```bash
> CREATE test_e1.txt
> WRITE test_e1.txt 0
0 
ETIRW
> READ test_e1.txt
```
**Expected**: Empty or single space (depending on implementation)

---

### E2: Skip Word Indices (Sparse Array)
```bash
> CREATE test_e2.txt
> WRITE test_e2.txt 0
0 First
5 Sixth
ETIRW
> READ test_e2.txt
```
**Expected**: `First     Sixth` (empty strings at indices 1-4, creating spaces)

---

### E3: Multiple Sentence Delimiters in One Update
```bash
> CREATE test_e3.txt
> WRITE test_e3.txt 0
0 Hello.
1 World!
2 How
3 are
4 you?
ETIRW
> READ test_e3.txt
```
**Expected**: Three sentences: `Hello.`, ` World!`, ` How are you?`

---

### E4: Sentence Delimiter in Middle of Word (e.g.)
```bash
> CREATE test_e4.txt
> WRITE test_e4.txt 0
0 For
1 e.g.
2 example
ETIRW
> READ test_e4.txt
```
**Expected**: Three sentences: `For e.`, `g.`, ` example`
(As per requirement: every period is a delimiter)

---

### E5: Multiple Periods in Sequence
```bash
> CREATE test_e5.txt
> WRITE test_e5.txt 0
0 Hello...
1 World
ETIRW
> READ test_e5.txt
```
**Expected**: Four sentences: `Hello.`, `.`, `.`, ` World`

---

### E6: Question and Exclamation Marks
```bash
> CREATE test_e6.txt
> WRITE test_e6.txt 0
0 What?!
1 Really?
ETIRW
> READ test_e6.txt
```
**Expected**: Three sentences: `What?`, `!`, ` Really?`

---

### E7: Update Same Word Multiple Times Before ETIRW
```bash
> CREATE test_e7.txt
> WRITE test_e7.txt 0
0 First
0 Second
0 Third
ETIRW
> READ test_e7.txt
```
**Expected**: `Third` (last update wins)

---

### E8: Write to Non-Existent Sentence (High Index)
```bash
> CREATE test_e8.txt
> WRITE test_e8.txt 5
0 Sentence
1 at
2 index
3 five
ETIRW
> READ test_e8.txt
```
**Expected**: Creates sentence at index 5 (file may have empty sentences 0-4)

---

### E9: Special Characters in Content
```bash
> CREATE test_e9.txt
> WRITE test_e9.txt 0
0 Hello@World
1 #hashtag
2 $money$
3 %percent%
ETIRW
> READ test_e9.txt
```
**Expected**: `Hello@World #hashtag $money$ %percent%`

---

### E10: Numbers as Content
```bash
> CREATE test_e10.txt
> WRITE test_e10.txt 0
0 123
1 456.789
2 0
ETIRW
> READ test_e10.txt
```
**Expected**: Two sentences: `123 456.`, `789 0`

---

### E11: Very Long Content
```bash
> CREATE test_e11.txt
> WRITE test_e11.txt 0
0 ThisIsAVeryLongWordWithNoSpacesAtAllJustToTestIfTheSystemCanHandleReallyLongWordsWithoutAnyIssuesWhatsoever
ETIRW
> READ test_e11.txt
```
**Expected**: The long word should be stored correctly

---

### E12: Unicode/Special Characters
```bash
> CREATE test_e12.txt
> WRITE test_e12.txt 0
0 Hello
1 世界
2 🌍
ETIRW
> READ test_e12.txt
```
**Expected**: `Hello 世界 🌍` (if Unicode is supported)

---

## CONCURRENT ACCESS TEST CASES

### C1: Same User Writes to Same Sentence Twice (Sequential)
```bash
> CREATE test_c1.txt
> WRITE test_c1.txt 0
0 First
ETIRW
> WRITE test_c1.txt 0
0 Second
ETIRW
> READ test_c1.txt
```
**Expected**: `Second` (second write overwrites first)

---

### C2: Two Users Write to Same Sentence (Should Block)

**Terminal 1 (Alice):**
```bash
> CREATE test_c2.txt
> WRITE test_c2.txt 0
0 Alice
1 is
2 writing
(Don't type ETIRW yet - keep lock)
```

**Terminal 2 (Bob):**
```bash
> WRITE test_c2.txt 0
```
**Expected**: `Error: sentence is already locked by another user`

**Terminal 1 (Alice):**
```bash
ETIRW
```

**Terminal 2 (Bob):**
```bash
> WRITE test_c2.txt 0
0 Bob
1 writes
2 now
ETIRW
> READ test_c2.txt
```
**Expected**: `Bob writes now`

---

### C3: Two Users Write to Different Sentences (Should Work Concurrently)

**Terminal 1 (Alice):**
```bash
> CREATE test_c3.txt
> WRITE test_c3.txt 0
0 Alice's
1 sentence.
(Keep lock held)
```

**Terminal 2 (Bob):**
```bash
> WRITE test_c3.txt 1
0 Bob's
1 sentence.
ETIRW
```
**Expected**: Bob's write succeeds immediately (no blocking)

**Terminal 1 (Alice):**
```bash
ETIRW
> READ test_c3.txt
```
**Expected**: `Alice's sentence. Bob's sentence.`

---

### C4: Three Users Writing to Three Different Sentences

**Terminal 1 (Alice):**
```bash
> CREATE test_c4.txt
> WRITE test_c4.txt 0
0 Alice
```

**Terminal 2 (Bob):**
```bash
> WRITE test_c4.txt 1
0 Bob
```

**Terminal 3 (Carol):**
```bash
> WRITE test_c4.txt 2
0 Carol
```

**All terminals type ETIRW, then:**
```bash
> READ test_c4.txt
```
**Expected**: `Alice Bob Carol` (all three sentences)

---

## PERMISSION/ACCESS TEST CASES

### P1: Write Without Permission (Assuming alice doesn't own bob_file.txt)
```bash
# Bob creates a file
# Terminal (Bob):
> CREATE bob_file.txt

# Terminal (Alice):
> WRITE bob_file.txt 0
```
**Expected**: `Error: no write access` or `Error: permission denied`

---

### P2: Write to Non-Existent File
```bash
> WRITE nonexistent.txt 0
```
**Expected**: `Error: file not found` or similar

---

### P3: Write After Giving Access

**Terminal (Bob):**
```bash
> CREATE bob_shared.txt
> ADDACCESS -W bob_shared.txt alice
```

**Terminal (Alice):**
```bash
> WRITE bob_shared.txt 0
0 Alice
1 can
2 write
ETIRW
```
**Expected**: Write succeeds

---

## UNDO TEST CASES

### U1: Write Then Undo
```bash
> CREATE test_u1.txt
> WRITE test_u1.txt 0
0 Original
1 text
ETIRW
> READ test_u1.txt
# Should show: Original text

> WRITE test_u1.txt 0
0 Modified
1 text
ETIRW
> READ test_u1.txt
# Should show: Modified text

> UNDO test_u1.txt
> READ test_u1.txt
```
**Expected**: `Original text` (reverts to previous version)

---

### U2: Multiple Writes Then Undo
```bash
> CREATE test_u2.txt
> WRITE test_u2.txt 0
0 Version1
ETIRW
> WRITE test_u2.txt 0
0 Version2
ETIRW
> WRITE test_u2.txt 0
0 Version3
ETIRW
> UNDO test_u2.txt
> READ test_u2.txt
```
**Expected**: `Version2` (undoes last write)

---

## SENTENCE INDEX UPDATE TEST CASES

### S1: Verify Sentence Indices After Write with Delimiters
```bash
> CREATE test_s1.txt
> WRITE test_s1.txt 0
0 One.
1 Two.
2 Three.
ETIRW
> READ test_s1.txt
# Should show: One. Two. Three. (3 sentences created)

> WRITE test_s1.txt 1
0 MODIFIED
ETIRW
> READ test_s1.txt
```
**Expected**: `One. MODIFIED. Three.` (sentence index 1 is "Two.")

---

### S2: Add Delimiter to Existing Sentence
```bash
> CREATE test_s2.txt
> WRITE test_s2.txt 0
0 HelloWorld
ETIRW
> READ test_s2.txt
# Should show: HelloWorld (1 sentence)

> WRITE test_s2.txt 0
0 Hello.
1 World
ETIRW
> READ test_s2.txt
```
**Expected**: `Hello. World` (2 sentences now)

---

## STRESS TEST CASES

### ST1: Many Word Updates (100+ words)
```bash
> CREATE test_st1.txt
> WRITE test_st1.txt 0
0 word0
1 word1
2 word2
...
100 word100
ETIRW
> READ test_st1.txt
```
**Expected**: All 101 words stored correctly

---

### ST2: Many Sentences (50+ sentences)
```bash
> CREATE test_st2.txt
> WRITE test_st2.txt 0
0 S0.
ETIRW
> WRITE test_st2.txt 1
0 S1.
ETIRW
...
> WRITE test_st2.txt 50
0 S50.
ETIRW
> READ test_st2.txt
```
**Expected**: File has 51 sentences

---

### ST3: Rapid Sequential Writes by Same User
```bash
> CREATE test_st3.txt
> WRITE test_st3.txt 0
0 W1
ETIRW
> WRITE test_st3.txt 0
0 W2
ETIRW
> WRITE test_st3.txt 0
0 W3
ETIRW
> WRITE test_st3.txt 0
0 W4
ETIRW
> WRITE test_st3.txt 0
0 W5
ETIRW
> READ test_st3.txt
```
**Expected**: `W5` (last write)

---

## ERROR HANDLING TEST CASES

### ER1: ETIRW Without WRITE
```bash
> ETIRW
```
**Expected**: `Unknown command: ETIRW` (ETIRW only valid within WRITE context)

---

### ER2: Empty Line During WRITE
```bash
> CREATE test_er2.txt
> WRITE test_er2.txt 0

0 Test
ETIRW
> READ test_er2.txt
```
**Expected**: Empty line ignored, file contains `Test`

---

### ER3: Invalid Word Index (Non-numeric)
```bash
> CREATE test_er3.txt
> WRITE test_er3.txt 0
abc Hello
ETIRW
> READ test_er3.txt
```
**Expected**: Line ignored or empty file (parsing fails)

---

### ER4: Negative Word Index
```bash
> CREATE test_er4.txt
> WRITE test_er4.txt 0
-1 Hello
ETIRW
> READ test_er4.txt
```
**Expected**: Error or line ignored

---

### ER5: Missing Content After Word Index
```bash
> CREATE test_er5.txt
> WRITE test_er5.txt 0
0
ETIRW
> READ test_er5.txt
```
**Expected**: Empty content at index 0

---

### ER6: Only Word Index, No Space or Content
```bash
> CREATE test_er6.txt
> WRITE test_er6.txt 0
0
1 Test
ETIRW
> READ test_er6.txt
```
**Expected**: ` Test` (empty at 0, "Test" at 1)

---

## VERIFICATION CHECKLIST

After running each test:
- [ ] Check file content with `READ` command
- [ ] Verify with `cat data/<filename>.txt`
- [ ] Check logs: `tail -f logs/storageserver.log`
- [ ] Verify locks released: Try WRITE again after ETIRW
- [ ] Check metadata: Verify sentence count if possible

## Quick Automated Test Script

Create a file `test_write.sh`:
```bash
#!/bin/bash

echo "Starting automated WRITE tests..."

# Start servers
./bin/nameserver 8000 &
NS_PID=$!
sleep 1
./bin/storageserver 127.0.0.1 9000 127.0.0.1 8000 &
SS_PID=$!
sleep 1

# Run tests
for i in {1..5}; do
    echo "Test $i: Basic Write"
    ./bin/client alice << EOF
CREATE test_auto_$i.txt
WRITE test_auto_$i.txt 0
0 Test
1 $i
ETIRW
READ test_auto_$i.txt
exit
EOF
    echo "---"
done

# Cleanup
kill $NS_PID $SS_PID
echo "Tests complete!"
```

Run with: `chmod +x test_write.sh && ./test_write.sh`
