# 🚀 Docs++ Manual Testing Guide

## Quick Start - How to Run the System

Your nameserver is currently running! Follow these steps:

### Step-by-Step Instructions

#### **Terminal 1: Name Server (Already Running!)**
```bash
cd /home/aishani-sood/Desktop/Monsoon25/OSN/C_Proj/course-project-the-context-switchers
./bin/nameserver 8000
```
✅ **This is already running in your terminal!**  
Keep this terminal open - it will show connection logs.

---

#### **Terminal 2: Storage Server** (Open a NEW terminal)
```bash
cd /home/aishani-sood/Desktop/Monsoon25/OSN/C_Proj/course-project-the-context-switchers
./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8000
```

**Command format:**
```
./bin/storageserver <storage_id> <host> <port> <nameserver_host> <nameserver_port>
```

**What this does:**
- Creates storage server with ID "store1"
- Listens on 0.0.0.0:9000
- Connects to nameserver at 127.0.0.1:8000
- Handles file storage and retrieval

**Expected output:**
```
Storage server starting...
Listening on 0.0.0.0:9000
Registered storage: store1
```

Keep this terminal open too!

---

#### **Terminal 3: Client** (Open another NEW terminal)
```bash
cd /home/aishani-sood/Desktop/Monsoon25/OSN/C_Proj/course-project-the-context-switchers

# Now you can run commands!
```

---

## 📝 Testing System Requirements

### 1️⃣ Test Data Persistence

```bash
# Create a file
./bin/client alice CREATE myfile.txt

# Add some content
./bin/client alice WRITE myfile.txt 0
# Type: 0 Hello
# Type: 1 world.
# Type: 2 Testing
# Type: 3 persistence.
# Type: ETIRW (to finish)

# Check it was saved
cat data/myfile.txt
cat metadata.json | grep myfile.txt

# ✅ Data Persistence: File exists in data/ and metadata.json
```

**Stop and restart servers:**
```bash
# In Terminal 1 & 2: Press Ctrl+C to stop
# Then restart both servers again
./bin/nameserver 8000 &
./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8000 &

# Check file still exists
./bin/client alice VIEW
./bin/client alice READ myfile.txt

# ✅ Data persisted after restart!
```

---

### 2️⃣ Test Access Control

```bash
# Alice creates a private file
./bin/client alice CREATE private.txt
./bin/client alice WRITE private.txt 0
# Type: 0 Secret
# Type: 1 data.
# Type: ETIRW

# Bob tries to read - should FAIL
./bin/client bob READ private.txt
# ❌ Expected: Error "no read access" (code 103)

# Alice grants read access to Bob
./bin/client alice ADDACCESS private.txt bob -R

# Bob tries to read again - should SUCCEED
./bin/client bob READ private.txt
# ✅ Expected: Shows "Secret data."

# Bob tries to write - should FAIL (only has read)
./bin/client bob WRITE private.txt 0
# ❌ Expected: Error "no write access" (code 103)

# Alice grants write access
./bin/client alice ADDACCESS private.txt bob -W

# Bob can now write
./bin/client bob WRITE private.txt 1
# Type: 1 modified
# Type: ETIRW
# ✅ Expected: Success

# ✅ Access Control working!
```

---

### 3️⃣ Test Logging

```bash
# Perform various operations
./bin/client alice CREATE logtest.txt
./bin/client alice READ logtest.txt
./bin/client bob CREATE bobfile.txt

# Check the logs (in a new terminal or after)
tail -50 nameserver.log

# ✅ Expected log entries with:
# - Timestamps (YYYY-MM-DD HH:MM:SS)
# - IP addresses (127.0.0.1)
# - Ports
# - Usernames (alice, bob)
# - Operations (CREATE, READ, etc.)
# - Status codes (0 for success)
```

**Sample expected log:**
```
2025-11-12 20:30:15 | NameServer | INFO | REQUEST | CREATE | from 127.0.0.1:45678 | user=alice | {"action": "CREATE", "username": "alice", "filename": "logtest.txt"}
2025-11-12 20:30:15 | NameServer | INFO | ✓ File created: logtest.txt by alice
2025-11-12 20:30:15 | NameServer | INFO | RESPONSE | CREATE | status=ok | code=0 | to 127.0.0.1
```

---

### 4️⃣ Test Error Handling

```bash
# Try to create duplicate file
./bin/client alice CREATE myfile.txt
./bin/client alice CREATE myfile.txt
# ✅ Expected: Error "file exists" (code 200)

# Try to read non-existent file
./bin/client alice READ nonexistent.txt
# ✅ Expected: Error "file not found" (code 201)

# Try to access as unknown user
./bin/client unknownuser CREATE test.txt
# ✅ Expected: Error "invalid username" (code 101)

# Try to delete someone else's file
./bin/client bob DELETE myfile.txt
# ✅ Expected: Error "permission denied" (code 102)

# Check error codes in logs
grep "error" nameserver.log
grep "code=" nameserver.log | grep -v "code=0"

# ✅ All errors have proper codes!
```

---

### 5️⃣ Test Efficient Search (O(1) HashMap)

```bash
# Create many files to test search performance
for i in {1..20}; do
    ./bin/client alice CREATE testfile$i.txt
done

# List all files - should be instant
time ./bin/client alice VIEW -a

# Read specific file - should be instant (O(1) lookup)
time ./bin/client alice READ testfile15.txt

# Check metadata lookup is O(1)
time ./bin/client alice INFO testfile10.txt

# ✅ All operations complete instantly regardless of file count
# ✅ HashMap provides O(1) lookups (better than O(N))
```

---

## 🧪 Additional Tests

### Test VIEW Command
```bash
# View user's files
./bin/client alice VIEW

# View all files
./bin/client alice VIEW -a

# View with details
./bin/client alice VIEW -l

# View all with details
./bin/client alice VIEW -al
```

### Test INFO Command
```bash
./bin/client alice INFO myfile.txt
# Shows: owner, size, permissions, last modified, etc.
```

### Test DELETE Command
```bash
./bin/client alice CREATE todelete.txt
./bin/client alice DELETE todelete.txt
# ✅ File removed from data/ and metadata.json
```

### Test UNDO Command
```bash
./bin/client alice CREATE undotest.txt
./bin/client alice WRITE undotest.txt 0
# Type: 0 Original
# Type: ETIRW

./bin/client alice WRITE undotest.txt 0
# Type: 0 Modified
# Type: ETIRW

./bin/client alice UNDO undotest.txt
./bin/client alice READ undotest.txt
# ✅ Should show "Original" (undo worked)
```

### Test LIST Command
```bash
./bin/client alice LIST
# Shows all registered users: alice, bob, carol, charlie
```

### Test STREAM Command
```bash
./bin/client alice CREATE streamtest.txt
./bin/client alice WRITE streamtest.txt 0
# Type: 0 Word1
# Type: 1 Word2
# Type: 2 Word3
# Type: ETIRW

./bin/client alice STREAM streamtest.txt
# ✅ Words appear one-by-one with 0.1s delay
```

### Test EXEC Command
```bash
# Create a shell script file
./bin/client alice CREATE script.sh
./bin/client alice WRITE script.sh 0
# Type: 0 echo
# Type: 1 "Hello
# Type: 2 from
# Type: 3 script"
# Type: ETIRW

./bin/client alice EXEC script.sh
# ✅ Executes on nameserver, returns output
```

---

## 📊 Verification Checklist

After testing, verify:

```bash
# 1. Check data persistence
ls -la data/          # Should have all created files
cat metadata.json     # Should have metadata for all files
wc -l metadata.json   # Should be 1 long line with JSON

# 2. Check logs exist and have content
wc -l nameserver.log storageserver.log
tail -20 nameserver.log
tail -20 storageserver.log

# 3. Check error codes
grep "error_code" nameserver.log | head -10

# 4. Count operations (shows system is active)
grep "REQUEST" nameserver.log | wc -l
grep "RESPONSE" nameserver.log | wc -l

# 5. Check access control in metadata
cat metadata.json | python3 -m json.tool | grep -A 5 "access"
```

---

## 🛑 How to Stop Servers

### If running in foreground:
```bash
# Press Ctrl+C in each terminal
```

### If running in background:
```bash
killall nameserver storageserver

# Or find and kill by PID
ps aux | grep nameserver
ps aux | grep storageserver
kill <PID>
```

---

## 🔧 Troubleshooting

### "Address already in use"
```bash
# Port 8000 or 9000 is in use
lsof -i :8000
lsof -i :9000
kill <PID>
```

### "Connection refused"
```bash
# Make sure nameserver is running first
# Then start storageserver
# Then run client commands
```

### Can't find executables
```bash
# Rebuild
make clean
make

# Check they exist
ls -la bin/
```

### Permission denied on script
```bash
chmod +x bin/nameserver
chmod +x bin/storageserver
chmod +x bin/client
```

---

## 📝 Expected File Structure After Testing

```
project/
├── bin/
│   ├── nameserver (running)
│   ├── storageserver (running)
│   └── client
├── data/
│   ├── myfile.txt
│   ├── private.txt
│   ├── testfile1.txt
│   ├── testfile2.txt
│   └── ... (all created files)
├── metadata.json (updated with all files)
├── nameserver.log (hundreds of entries)
└── storageserver.log (many entries)
```

---

## ✅ System Requirements Verification

After manual testing, you should observe:

| Requirement | What to Check | Where to Look |
|------------|---------------|---------------|
| **Data Persistence** | Files survive restart | `data/`, `metadata.json` |
| **Access Control** | Bob can't read alice's files | Client error messages |
| **Logging** | All operations logged | `nameserver.log`, `storageserver.log` |
| **Error Handling** | Error codes in responses | Client output, logs |
| **Efficient Search** | Instant file lookups | Command response time |

---

## 🎯 Quick Demo Script

Copy-paste these commands for a quick demonstration:

```bash
# Terminal 1: Start nameserver (already running!)

# Terminal 2: Start storage server
./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8000

# Terminal 3: Run tests
./bin/client alice CREATE demo.txt
./bin/client alice WRITE demo.txt 0
# Type: 0 Hello 1 world. ETIRW

./bin/client alice READ demo.txt
./bin/client bob READ demo.txt  # Should fail
./bin/client alice ADDACCESS demo.txt bob -R
./bin/client bob READ demo.txt  # Should work now!

./bin/client alice VIEW -al
./bin/client alice INFO demo.txt

# Check results
tail -30 nameserver.log
cat data/demo.txt
cat metadata.json | python3 -m json.tool | head -30
```

---

**Your nameserver is running - now open 2 more terminals and start testing!** 🚀
