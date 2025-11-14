# WRITE Command Requirements Test

## Requirements Summary

1. ✅ **Write Access Check**: Before allowing WRITE, check if user has write permissions
2. ✅ **Sentence Locking**: WRITE locks the sentence for other users
3. ✅ **Word-Level Updates**: Users can update content at word level using `<word_index> <content>`
4. ✅ **Multiple Updates**: Users can update the sentence multiple times before ETIRW
5. ✅ **ETIRW**: Relieves the sentence lock, allowing other users to write
6. ✅ **Sentence Delimiter Recognition**: System recognizes `.`, `!`, `?` as sentence delimiters
7. ✅ **Sentence Index Update**: After each WRITE completion, sentence indices update if delimiters create new sentences
8. ✅ **Delimiter in Middle of Words**: Even "e.g." or "Umm… ackchually!" creates separate sentences

## Implementation Status

### ✅ Currently Implemented:
- Write access verification through nameserver
- Sentence-level locking (prevents concurrent writes to same sentence)
- Word-level updates via UPDATE_WORD action
- Multiple word updates before ETIRW
- Lock release on ETIRW
- Sentence delimiter recognition (`.`, `!`, `?`)
- **NEW**: Re-splitting of content after WRITE to update sentence indices

### 🔧 Recent Fix:
The `handle_unlock_sentence` function now:
1. Applies pending word edits to the sentence
2. Reconstructs the full file content
3. **Re-splits the content** to recognize new sentence delimiters
4. Writes the updated content with correct sentence boundaries

This ensures that if a user writes:
```
0 Hello.
1 World!
```
The system will recognize this as TWO sentences: "Hello." and "World!"

## Test Cases

### Test 1: Basic Word-Level Update
```bash
> CREATE test1.txt
> WRITE test1.txt 0
0 Hello
1 World
ETIRW
> READ test1.txt
Hello World
```
**Expected**: File contains "Hello World"

### Test 2: Sentence Delimiter - Period
```bash
> CREATE test2.txt
> WRITE test2.txt 0
0 Hello.
1 World
ETIRW
> READ test2.txt
Hello. World
```
**Expected**: File contains two sentences: "Hello." and " World"

### Test 3: Multiple Delimiters
```bash
> CREATE test3.txt
> WRITE test3.txt 0
0 Hello.
1 How
2 are
3 you?
4 I'm
5 fine!
ETIRW
> READ test3.txt
Hello. How are you? I'm fine!
```
**Expected**: Three sentences: "Hello.", " How are you?", " I'm fine!"

### Test 4: Delimiter in Middle of Word
```bash
> CREATE test4.txt
> WRITE test4.txt 0
0 For
1 e.g.
2 example
ETIRW
> READ test4.txt
For e.g. example
```
**Expected**: Three sentences: "For e.", "g.", " example"
(As per requirement: "every period is a sentence delimiter, even if it is in the middle of a word like 'e.g.'")

### Test 5: Concurrent Write to Same Sentence (Should Block)

**Terminal 1 (Alice)**:
```bash
> WRITE test5.txt 0
0 Alice
1 is
2 writing
(Don't type ETIRW yet - keep lock held)
```

**Terminal 2 (Bob)**:
```bash
> WRITE test5.txt 0
Error: sentence is already locked by another user
```

**Back to Terminal 1 (Alice)**:
```bash
ETIRW
Unlocked and update complete
```

**Back to Terminal 2 (Bob)**:
```bash
> WRITE test5.txt 0
(Now it should work)
0 Bob
1 can
2 write
ETIRW
```

**Expected**: Bob is blocked while Alice holds the lock, can write after Alice releases

### Test 6: Concurrent Write to Different Sentences (Should Work)

**Terminal 1 (Alice)**:
```bash
> CREATE test6.txt
> WRITE test6.txt 0
0 First
1 sentence
(Keep lock held)
```

**Terminal 2 (Bob)**:
```bash
> WRITE test6.txt 1
0 Second
1 sentence
ETIRW
```

**Terminal 1 (Alice)**:
```bash
ETIRW
```

**Expected**: Both should succeed as they're writing to different sentences

### Test 7: Sentence Index Update After Write
```bash
> CREATE test7.txt
> WRITE test7.txt 0
0 One.
1 Two.
2 Three.
ETIRW
> READ test7.txt
One. Two. Three.
```

Now the file has 3 sentences. To verify:
```bash
> WRITE test7.txt 1
0 MODIFIED
ETIRW
> READ test7.txt
One. MODIFIED. Three.
```

**Expected**: Sentence at index 1 ("Two.") is replaced with "MODIFIED."

### Test 8: No Write Permission
```bash
# Assuming alice doesn't have write access to bob_private.txt
> WRITE bob_private.txt 0
Error: no write access
```

**Expected**: Error message about no write permission

### Test 9: Appending New Sentence
```bash
> CREATE test9.txt
> WRITE test9.txt 0
0 First
1 sentence.
ETIRW
> WRITE test9.txt 1
0 Second
1 sentence.
ETIRW
> READ test9.txt
First sentence. Second sentence.
```

**Expected**: File grows with new sentences

## How to Run Tests

### 1. Start Servers
```bash
# Terminal 1: Nameserver
./bin/nameserver 8000

# Terminal 2: Storage Server
./bin/storageserver 127.0.0.1 9000 127.0.0.1 8000
```

### 2. Run Client Tests
```bash
# Terminal 3: Run test cases
./bin/client alice
```

### 3. Check Logs
```bash
tail -f logs/storageserver.log
```

Look for:
- `✓ Lock acquired: <filename> sent=<N> by <user>`
- `✓ Lock released: <filename> sent=<N> by <user>`
- `✗ Lock denied: <filename> sent=<N> (already locked by <user>)`

### 4. Verify File Content
```bash
cat data/<filename>.txt
```

## Implementation Details

### Sentence Splitting Logic (common.c)
```c
// Splits on '.', '!', '?' - INCLUDING in middle of words
for (int i = 0; text[i] != '\0'; i++) {
    current[idx++] = text[i];
    
    if (text[i] == '.' || text[i] == '!' || text[i] == '?') {
        current[idx] = '\0';
        add_string(sentences, current);
        idx = 0;
        // Reset for next sentence
    }
}
```

### Unlock with Re-splitting (storageserver.c)
```c
// Apply word edits
// ... join words into new_sentence ...

// Reconstruct and re-split to handle new delimiters
char* temp_content = join_sentences(sentences);
free_string_array(sentences);

// Re-split recognizes new sentence delimiters
sentences = split_sentences(temp_content);
free(temp_content);

// Write final content
char* new_content = join_sentences(sentences);
write_file_content(filepath, new_content);
```

This ensures that sentence indices are updated after each WRITE completion.

## Notes

- The system treats EVERY `.`, `!`, `?` as a sentence delimiter, regardless of context
- Sentence indices are 0-based
- Word indices within a sentence are 0-based
- Concurrent reads are always allowed (no read locks)
- Only one user can write to a specific sentence at a time
- Different users can write to different sentences simultaneously
