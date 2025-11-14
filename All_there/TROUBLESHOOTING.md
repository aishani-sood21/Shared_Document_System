# 🔧 Storage Server Registration Troubleshooting Guide

## Common Issues & Solutions

### Issue 1: "Connection refused" Error

**Cause:** Nameserver is not running or not listening on the specified port.

**Solution:**
```bash
# 1. Make sure nameserver is running FIRST
# Terminal 1:
./bin/nameserver 8000

# Wait for this output:
# NameServer listening on port 8000

# 2. Then start storage server in Terminal 2
./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8000
```

**Check if nameserver is running:**
```bash
ps aux | grep nameserver
netstat -tulpn | grep 8000
# Or
lsof -i :8000
```

---

### Issue 2: "Address already in use"

**Cause:** Port 8000 or 9000 is already in use.

**Solution:**
```bash
# Find what's using the port
lsof -i :8000
lsof -i :9000

# Kill the process
kill -9 <PID>

# Or kill all nameserver/storageserver processes
killall nameserver storageserver

# Then start fresh
./bin/nameserver 8000
./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8000
```

---

### Issue 3: Nameserver exits immediately

**Cause:** Error in binding or listening.

**Solution:**
```bash
# Check if port is available
lsof -i :8000

# Try a different port
./bin/nameserver 8001

# Then update storage server command
./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8001
```

---

### Issue 4: No output from storage server

**Cause:** Connection successful but no confirmation message.

**Check:**
```bash
# Look at nameserver terminal - should show:
# NameServer | INFO | REQUEST | REGISTER_STORAGE | from 127.0.0.1:xxxxx
# NameServer | INFO | EVENT | Storage server registered: store1

# Check logs
tail -10 nameserver.log

# Should see registration request
```

---

### Issue 5: "Failed to register with nameserver"

**Possible causes and solutions:**

#### A) Wrong nameserver host/port
```bash
# Make sure nameserver is on 127.0.0.1:8000
# If you changed nameserver port to 8001:
./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8001
#                                            ↑ match nameserver port
```

#### B) Nameserver not accepting connections
```bash
# Check if nameserver socket is listening
netstat -an | grep 8000 | grep LISTEN

# Should show:
# tcp        0      0 0.0.0.0:8000            0.0.0.0:*               LISTEN
```

#### C) Firewall blocking connections (unlikely on localhost)
```bash
# Temporarily disable firewall
sudo ufw disable

# Or allow port
sudo ufw allow 8000
```

---

## 📋 Step-by-Step Debugging

### Step 1: Clean slate
```bash
# Kill all existing processes
killall nameserver storageserver 2>/dev/null

# Check nothing is running
ps aux | grep -E "nameserver|storageserver" | grep -v grep

# Check ports are free
lsof -i :8000
lsof -i :9000
```

### Step 2: Start nameserver with verbose output
```bash
# Terminal 1
./bin/nameserver 8000

# Expected output:
2025-11-12 XX:XX:XX | NameServer | INFO | ====================================
2025-11-12 XX:XX:XX | NameServer | INFO | Name Server starting...
2025-11-12 XX:XX:XX | NameServer | INFO | Listening on 0.0.0.0:8000
2025-11-12 XX:XX:XX | NameServer | INFO | ====================================
NameServer listening on port 8000

# If you DON'T see "listening on port 8000", there's a problem!
```

### Step 3: Verify nameserver is listening
```bash
# In a new terminal (Terminal 4):
netstat -tulpn 2>/dev/null | grep 8000
# Or
lsof -i :8000

# Should show nameserver process listening
```

### Step 4: Start storage server
```bash
# Terminal 2
./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8000

# Watch Terminal 1 (nameserver) - you should see:
2025-11-12 XX:XX:XX | NameServer | INFO | REQUEST | REGISTER_STORAGE | from 127.0.0.1:xxxxx | user=unknown
2025-11-12 XX:XX:XX | NameServer | INFO | EVENT | Storage server registered: store1 at 0.0.0.0:9000
2025-11-12 XX:XX:XX | NameServer | INFO | RESPONSE | REGISTER_STORAGE | status=ok | code=0
```

### Step 5: If still failing, check network connectivity
```bash
# Test if nameserver port is reachable
telnet 127.0.0.1 8000

# Or
nc -zv 127.0.0.1 8000

# Should connect successfully
```

---

## 🔍 Manual Connection Test

Test the connection manually:

```bash
# Terminal 1: Start nameserver
./bin/nameserver 8000

# Terminal 2: Test connection with netcat
echo '{"action":"REGISTER_STORAGE","host":"0.0.0.0","port":9000}' | nc 127.0.0.1 8000

# Should return JSON response with storage_id
```

---

## 🐛 Debug Mode

Add debug output to see what's happening:

```bash
# Before starting storage server, enable verbose mode
strace ./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8000 2>&1 | grep connect

# This shows system calls and where connection might be failing
```

---

## ✅ Working Example

Here's the exact sequence that should work:

```bash
# Terminal 1
cd /home/aishani-sood/Desktop/Monsoon25/OSN/C_Proj/course-project-the-context-switchers
./bin/nameserver 8000

# Wait for "NameServer listening on port 8000"

# Terminal 2
cd /home/aishani-sood/Desktop/Monsoon25/OSN/C_Proj/course-project-the-context-switchers
./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8000

# Expected in Terminal 2:
# 2025-11-12 XX:XX:XX | StorageServer | INFO | ====================================
# 2025-11-12 XX:XX:XX | StorageServer | INFO | StorageServer starting...
# 2025-11-12 XX:XX:XX | StorageServer | INFO | Listening on 0.0.0.0:9000
# 2025-11-12 XX:XX:XX | StorageServer | INFO | ====================================
# Registered storage: store1

# Expected in Terminal 1:
# 2025-11-12 XX:XX:XX | NameServer | INFO | REQUEST | REGISTER_STORAGE | from 127.0.0.1:xxxxx
# 2025-11-12 XX:XX:XX | NameServer | INFO | EVENT | Storage server registered: store1 at 0.0.0.0:9000
# 2025-11-12 XX:XX:XX | NameServer | INFO | RESPONSE | REGISTER_STORAGE | status=ok | code=0
```

---

## 📝 Checklist

Before running, verify:

- [ ] Executables are built: `ls -la bin/`
- [ ] No servers running: `ps aux | grep nameserver`
- [ ] Ports are free: `lsof -i :8000` and `lsof -i :9000`
- [ ] You're in the project directory
- [ ] Nameserver starts FIRST
- [ ] You see "NameServer listening on port 8000"
- [ ] Storage server uses correct nameserver host:port

---

## 🆘 Still Not Working?

### Check the logs:
```bash
# Check if logs were created
ls -la *.log

# Look for errors
tail -50 nameserver.log
tail -50 storageserver.log
grep -i error *.log
```

### Rebuild the project:
```bash
make clean
make

# Check compilation succeeded
echo $?  # Should be 0

# Verify executables exist and are executable
ls -lh bin/
file bin/nameserver
file bin/storageserver
```

### Try minimal test:
```bash
# Just start nameserver and check it's working
./bin/nameserver 8000 &
sleep 2
ps aux | grep nameserver
lsof -i :8000
kill %1
```

---

## 💡 Most Common Solution

**The #1 issue is starting storage server before nameserver is ready!**

**Correct order:**
1. Start nameserver → wait for "listening" message
2. Start storage server → should register immediately
3. Start client

**Wrong order:**
1. Start storage server → ERROR: connection refused
2. Start nameserver → storage server already exited with error

---

**What specific error message are you seeing?** Share the exact output and I can help diagnose! 🔍
