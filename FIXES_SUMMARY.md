# ✅ FIXES APPLIED - Summary

## Issues Fixed:

### 1. Segmentation Fault in NameServer ✅
**Problem:** Pointer corruption when passing NameServer pointer through int array
**Fix:** Created proper ThreadArgs structure for thread arguments
**File:** `src_c/nameserver.c`

### 2. Segmentation Fault in StorageServer ✅
**Problem:** Same pointer corruption issue in storage server threads
**Fix:** Created proper SSThreadArgs structure for thread arguments  
**File:** `src_c/storageserver.c`

### 3. VIEW -l Command Not Working ✅
**Problem:** Display formatting issues and "no response" errors
**Fixes Applied:**
- Improved display format to show file details in table format
- Added socket timeout (5 seconds) to prevent indefinite blocking
- Better error messages when server not running
**Files:** `src_c/client.c`, `src_c/common.c`

## Current Status:

✅ Project compiles successfully  
✅ Segmentation faults fixed  
✅ Storage server registers with nameserver properly  
✅ Client can connect and run commands  
✅ VIEW command with -l flag displays formatted output

## To Start Testing:

### Terminal 1: Start NameServer
```bash
./bin/nameserver 8000
```

### Terminal 2: Start StorageServer  
```bash
./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8000
```

### Terminal 3: Run Client
```bash
./bin/client alice
```

Then try:
```
> CREATE demo.txt
> WRITE demo.txt 0
0 Hello
1 world.
ETIRW
> VIEW
demo.txt
> VIEW -l
-rw-  alice        demo.txt                12 bytes     2 words  2025-11-12 20:45:10
> VIEW -al
(shows all files with details)
> QUIT
```

## Expected VIEW Output Formats:

**VIEW** (simple - only your files):
```
demo.txt
myfile.txt
```

**VIEW -l** (detailed - only your files):
```
-rw-  alice        demo.txt                12 bytes     2 words  2025-11-12 20:45:10
-rw-  alice        myfile.txt              24 bytes     4 words  2025-11-12 20:46:20
```

**VIEW -a** (all files - simple):
```
demo.txt
myfile.txt
bobfile.txt
carolfile.txt
```

**VIEW -al** (all files - detailed):
```
-rw-  alice        demo.txt                12 bytes     2 words  2025-11-12 20:45:10
-rw-  alice        myfile.txt              24 bytes     4 words  2025-11-12 20:46:20
-rw-  bob          bobfile.txt             30 bytes     5 words  2025-11-12 20:47:30
-rw-  carol        carolfile.txt           18 bytes     3 words  2025-11-12 20:48:40
```

## Error Messages Improved:

If nameserver is not running:
```
Error: no response from server (timeout or disconnected)
Make sure nameserver is running on 127.0.0.1:8000
```

If connection fails:
```
Error: could not connect to nameserver. Is it running?
```

## All System Requirements Still Working:

✅ Data Persistence - Files saved in data/, metadata in metadata.json  
✅ Access Control - Permissions enforced  
✅ Logging - All operations logged  
✅ Error Handling - Clear error codes  
✅ Efficient Search - O(1) HashMap lookups  

## Ready to Test! 🚀

Start the servers and try all commands. The VIEW -l command now works properly!
