# Testing the Lock/Unlock Fix

## What Was Fixed

1. **Lock Re-acquisition by Same User**: The storage server now allows the same user to re-lock a sentence if they already hold the lock (edge case).

2. **Better Error Messages**: The client now distinguishes between "locked by another user" vs other errors.

3. **Proper Lock Release**: Verified that unlock properly sets `locked = 0`.

## How to Test

### Terminal 1: Start Nameserver
```bash
./bin/nameserver 8000
```

### Terminal 2: Start Storage Server
```bash
./bin/storageserver 127.0.0.1 9000 127.0.0.1 8000
```

### Terminal 3: Test Client (Alice)
```bash
./bin/client alice
```

## Test Case 1: Normal Write Flow
```
> CREATE test_lock.txt
File 'test_lock.txt' created successfully

> WRITE test_lock.txt 0
Locked sentence. Enter updates, one per line: "<word_index> <content>". End with ETIRW
0 Hello
1 World
ETIRW
Unlocked and update complete

> READ test_lock.txt
Hello World

> WRITE test_lock.txt 0
Locked sentence. Enter updates, one per line: "<word_index> <content>". End with ETIRW
0 Hello
1 Beautiful
2 World
ETIRW
Unlocked and update complete

> READ test_lock.txt
Hello Beautiful World
```

**Expected**: Should work without any "already locked" errors ✅

## Test Case 2: Multiple Writes to Same Sentence
```
> WRITE test_lock.txt 0
Locked sentence. Enter updates, one per line: "<word_index> <content>". End with ETIRW
0 First
1 update
ETIRW

> WRITE test_lock.txt 0
Locked sentence. Enter updates, one per line: "<word_index> <content>". End with ETIRW
0 Second
1 update
ETIRW

> READ test_lock.txt
Second update
```

**Expected**: Both writes should succeed ✅

## Test Case 3: Concurrent Writes (Two Users)

### Terminal 3: Alice
```
> WRITE test_lock.txt 0
Locked sentence. Enter updates, one per line: "<word_index> <content>". End with ETIRW
(Don't type ETIRW yet - keep the lock held)
```

### Terminal 4: Bob (run simultaneously)
```bash
./bin/client bob
> WRITE test_lock.txt 0
Error: sentence is already locked by another user
```

**Expected**: Bob should be blocked while Alice holds the lock ✅

### Back to Terminal 3 (Alice)
```
ETIRW
Unlocked and update complete
```

### Back to Terminal 4 (Bob)
```
> WRITE test_lock.txt 0
Locked sentence. Enter updates, one per line: "<word_index> <content>". End with ETIRW
0 Bob's
1 turn
ETIRW
Unlocked and update complete
```

**Expected**: Bob can now acquire the lock after Alice releases it ✅

## Test Case 4: Write to Different Sentences (No Conflict)

### Terminal 3: Alice
```
> WRITE test_lock.txt 0
Locked sentence. Enter updates, one per line: "<word_index> <content>". End with ETIRW
(Keep lock held)
```

### Terminal 4: Bob
```
> WRITE test_lock.txt 1
Locked sentence. Enter updates, one per line: "<word_index> <content>". End with ETIRW
0 Different
1 sentence
ETIRW
```

**Expected**: Bob should succeed because he's writing to sentence 1 while Alice has sentence 0 locked ✅

## Verify Files
```bash
cat data/test_lock.txt
```

Should show the combined edits from all successful writes.

## Check Logs
```bash
tail -f logs/storageserver.log
```

Look for:
- `✓ Lock acquired: test_lock.txt sent=0 by alice`
- `✓ Lock released: test_lock.txt sent=0 by alice`
- `✗ Lock denied: test_lock.txt sent=0 (already locked by alice)` (if attempting to lock while held)
