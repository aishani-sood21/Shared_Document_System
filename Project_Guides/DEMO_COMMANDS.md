# Quick Demo Commands - Copy & Paste Ready

## Setup (3 terminals)
```bash
# Terminal 1 - NameServer
./bin/nameserver 8000

# Terminal 2 - StorageServer 1
./bin/storageserver 127.0.0.1 8000 9001

# Terminal 3 - StorageServer 2  
./bin/storageserver 127.0.0.1 8000 9002
```

## Demo 1: Core Features (Terminal 4)
```bash
./bin/client alice
CREATE demo.txt
WRITE demo.txt 0
Hello from Docs++
This is a distributed file system
.
READ demo.txt
INFO demo.txt
LIST
exit
```

## Demo 2: Folders (Terminal 4)
```bash
./bin/client alice
CREATEFOLDER /projects
CREATEFOLDER /projects/docs
MOVE demo.txt /projects/docs
VIEWFOLDER /
VIEWFOLDER /projects
VIEWFOLDER /projects/docs
exit
```

## Demo 3: Checkpoints (Terminal 4)
```bash
./bin/client alice
CREATE versioned.txt
WRITE versioned.txt 0
Version 1
.
CHECKPOINT versioned.txt v1
WRITE versioned.txt 0
Version 2 - Updated
.
CHECKPOINT versioned.txt v2
LISTCHECKPOINTS versioned.txt
VIEWCHECKPOINT versioned.txt v1
READ versioned.txt
REVERT versioned.txt v1
READ versioned.txt
exit
```

## Demo 4: Access Requests (3 terminals)
```bash
# Terminal 4 (alice)
./bin/client alice
CREATE secret.txt
WRITE secret.txt 0
Secret data
.
exit

# Terminal 5 (bob)
./bin/client bob
READ secret.txt
# ^ Should fail
REQUESTACCESS secret.txt read
# ^ Note request_id
exit

# Terminal 4 (alice)
./bin/client alice
VIEWREQUESTS
APPROVEREQUEST req_1_1731694800
# ^ Use actual request_id from VIEWREQUESTS
exit

# Terminal 5 (bob)
./bin/client bob
READ secret.txt
# ^ Should succeed now
exit
```

## Demo 5: Replication Check
```bash
# Check nameserver log for replication
tail -20 nameserver.log | grep -i replicate
```

## Demo 6: Fault Tolerance
```bash
# Terminal 4 - Create replicated file
./bin/client alice
CREATE important.txt
WRITE important.txt 0
Critical data that needs replication
.
exit

# Kill StorageServer 1 (Terminal 2)
# Press Ctrl+C

# Terminal 4 - Access file (failover)
./bin/client alice
READ important.txt
INFO important.txt
exit

# Check failover in log
tail -20 nameserver.log | grep -i "promoted\|replica"

# Restart StorageServer 1 (Terminal 2)
./bin/storageserver 127.0.0.1 8000 9001
```

## All Features in One Session
```bash
./bin/client alice
# Core
CREATE all_features.txt
LIST
WRITE all_features.txt 0
Testing all features
.
READ all_features.txt

# Folders
CREATEFOLDER /demo
MOVE all_features.txt /demo
VIEWFOLDER /demo

# Checkpoints
CHECKPOINT all_features.txt baseline
WRITE all_features.txt 1
Added line 2
.
CHECKPOINT all_features.txt v2
LISTCHECKPOINTS all_features.txt

# Access
ADDACCESS -R all_features.txt bob
INFO all_features.txt

exit
```

## Cleanup
```bash
pkill -9 nameserver
pkill -9 storageserver
rm -f data/*.txt
```

## Quick Verification
```bash
# Check logs
tail -50 nameserver.log
grep "error_code" nameserver.log | tail -20
grep "replicated" nameserver.log
grep "checkpoint" nameserver.log
grep "Access request" nameserver.log
```
