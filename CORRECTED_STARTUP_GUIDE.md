# 🚀 CORRECTED: How to Start Docs++ System

## Complete Command Reference

### Terminal 1: Name Server
```bash
cd /home/aishani-sood/Desktop/Monsoon25/OSN/C_Proj/course-project-the-context-switchers

./bin/nameserver 8000
```

**Format:** `./bin/nameserver <port>`
- Default port: 8000 (can be changed)
- **Keep this terminal running!**

---

### Terminal 2: Storage Server
```bash
cd /home/aishani-sood/Desktop/Monsoon25/OSN/C_Proj/course-project-the-context-switchers

./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8000
```

**Format:** `./bin/storageserver <storage_id> <host> <port> <nameserver_host> <nameserver_port>`

**Parameters:**
- `storage_id`: Unique identifier (e.g., "store1", "store2")
- `host`: Storage server host (use "0.0.0.0" to listen on all interfaces)
- `port`: Storage server port (e.g., 9000)
- `nameserver_host`: Where nameserver is running (e.g., "127.0.0.1")
- `nameserver_port`: Nameserver port (e.g., 8000)

**Keep this terminal running too!**

---

### Terminal 3: Client (Interactive)
```bash
cd /home/aishani-sood/Desktop/Monsoon25/OSN/C_Proj/course-project-the-context-switchers

# Start interactive client
./bin/client alice
```

**Format:** `./bin/client <username>`
- Opens interactive CLI where you can type commands

**Interactive Commands:**
```
> CREATE myfile.txt
> WRITE myfile.txt 0
> READ myfile.txt
> VIEW -al
> INFO myfile.txt
> ADDACCESS myfile.txt bob -R
> DELETE myfile.txt
> LIST
> QUIT
```

---

## 🎯 Step-by-Step Testing

### Step 1: Start Nameserver (Terminal 1)
```bash
./bin/nameserver 8000
```
Expected output:
```
2025-11-12 20:45:00 | NameServer | INFO | ====================================
2025-11-12 20:45:00 | NameServer | INFO | Name Server starting...
2025-11-12 20:45:00 | NameServer | INFO | Listening on 0.0.0.0:8000
2025-11-12 20:45:00 | NameServer | INFO | ====================================
```
✅ Leave this running!

---

### Step 2: Start Storage Server (Terminal 2)
```bash
./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8000
```
Expected output:
```
2025-11-12 20:45:05 | StorageServer | INFO | ====================================
2025-11-12 20:45:05 | StorageServer | INFO | StorageServer starting...
2025-11-12 20:45:05 | StorageServer | INFO | Listening on 0.0.0.0:9000
2025-11-12 20:45:05 | StorageServer | INFO | ====================================
Registered storage: store1
```
✅ Leave this running!

You should see a message in Terminal 1 about storage registration:
```
2025-11-12 20:45:05 | NameServer | INFO | REQUEST | REGISTER_STORAGE | from 127.0.0.1:xxxxx
2025-11-12 20:45:05 | NameServer | INFO | EVENT | Storage server registered: store1 at 0.0.0.0:9000
```

---

### Step 3: Run Client Commands (Terminal 3)

#### Option A: Interactive Mode
```bash
./bin/client alice
```

Then type commands:
```
> CREATE test.txt
Status: ok, File created successfully

> WRITE test.txt 0
Sentence 0 locked. Type words (word_index word):
0 Hello
1 world.
ETIRW
Write completed successfully

> READ test.txt
Hello world.

> VIEW -al
-rw-  alice     test.txt     12 bytes    2 words    2025-11-12 20:45:10

> QUIT
```

#### Option B: Check Available Commands
Type `HELP` in interactive mode:
```
> HELP
Available commands:
  CREATE <filename>
  DELETE <filename>
  READ <filename>
  WRITE <filename> <sentence_index>
  INFO <filename>
  VIEW [flags]
  STREAM <filename>
  UNDO <filename>
  LIST
  ADDACCESS <filename> <username> <-R|-W>
  REMACCESS <filename> <username>
  EXEC <filename>
  QUIT
```

---

## 📊 Test All System Requirements

### 1. Data Persistence Test
```bash
# Terminal 3
./bin/client alice
> CREATE persist.txt
> WRITE persist.txt 0
0 Testing
1 persistence.
ETIRW
> QUIT

# Stop both servers (Ctrl+C in Terminal 1 & 2)

# Restart servers
# Terminal 1: ./bin/nameserver 8000
# Terminal 2: ./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8000

# Check file still exists
./bin/client alice
> VIEW
persist.txt
> READ persist.txt
Testing persistence.
```
✅ **Data persisted!**

---

### 2. Access Control Test
```bash
./bin/client alice
> CREATE private.txt
> WRITE private.txt 0
0 Secret
ETIRW
> QUIT

./bin/client bob
> READ private.txt
Error: no read access (code 103)
> QUIT

./bin/client alice
> ADDACCESS private.txt bob -R
Access granted successfully
> QUIT

./bin/client bob
> READ private.txt
Secret
```
✅ **Access control working!**

---

### 3. Logging Test
```bash
# In Terminal 3 or new terminal
tail -f nameserver.log

# You'll see entries like:
# 2025-11-12 20:45:10 | NameServer | INFO | REQUEST | CREATE | from 127.0.0.1:xxxxx | user=alice | {...}
# 2025-11-12 20:45:10 | NameServer | INFO | ✓ File created: test.txt by alice
# 2025-11-12 20:45:10 | NameServer | INFO | RESPONSE | CREATE | status=ok | code=0 | to 127.0.0.1
```
✅ **All operations logged with timestamps, IPs, users!**

---

### 4. Error Handling Test
```bash
./bin/client alice
> CREATE test.txt
Status: ok

> CREATE test.txt
Error: file exists (code 200)

> READ nonexistent.txt
Error: file not found (code 201)

> DELETE bobfile.txt
Error: permission denied (code 102)
```
✅ **Clear error codes!**

---

### 5. Efficient Search Test
```bash
./bin/client alice
> CREATE file1.txt
> CREATE file2.txt
# ... create many files

> INFO file1.txt
# Instant response - O(1) HashMap lookup!

> VIEW -a
# All files listed instantly
```
✅ **O(1) lookups via HashMap!**

---

## 🔍 Verify Implementation

### Check Data Persistence
```bash
ls -la data/          # All files stored
cat metadata.json     # Metadata persisted
```

### Check Logs
```bash
wc -l nameserver.log storageserver.log
tail -30 nameserver.log
grep "REQUEST" nameserver.log | wc -l
```

### Check Error Codes
```bash
grep "error_code" nameserver.log | head -20
```

---

## 🛑 How to Stop

### Stop Servers
In Terminal 1 & 2: Press **Ctrl+C**

Or from any terminal:
```bash
killall nameserver storageserver
```

### Check if stopped
```bash
ps aux | grep nameserver
ps aux | grep storageserver
```

---

## ⚙️ Multiple Storage Servers

You can run multiple storage servers:

**Terminal 2:**
```bash
./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8000
```

**Terminal 4 (new):**
```bash
./bin/storageserver store2 0.0.0.0 9001 127.0.0.1 8000
```

Both will register with the nameserver!

---

## 🐛 Troubleshooting

### "Address already in use"
```bash
lsof -i :8000
lsof -i :9000
kill <PID>
```

### "Connection refused"
- Make sure nameserver started first
- Check nameserver is running: `ps aux | grep nameserver`

### "Failed to register with nameserver"
- Nameserver must be running before starting storage server
- Check nameserver host/port are correct

### Executables not found
```bash
make clean
make
ls -la bin/
```

---

## ✅ Quick Command Summary

```bash
# Terminal 1
./bin/nameserver 8000

# Terminal 2
./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8000

# Terminal 3
./bin/client alice
> CREATE test.txt
> WRITE test.txt 0
> READ test.txt
> VIEW -al
> QUIT

# Check results
cat data/test.txt
tail -20 nameserver.log
cat metadata.json | python3 -m json.tool | head -30
```

---

**All commands are now correct! Start testing your system requirements! 🚀**
