# Docs++ - Distributed Collaborative Document System

A distributed file system implemented in C with multi-client support, real-time collaboration, sentence-level locking, and comprehensive access control.

## 🎯 Overview

Docs++ is a network file system (NFS) inspired distributed document editing platform built from scratch in C. It features a Name Server for coordination, multiple Storage Servers for data redundancy, and a CLI client for user interaction. The system supports collaborative editing with fine-grained locking, hierarchical folder organization, checkpoint-based version control, and access request workflows.

**Course:** Operating Systems & Networks (OSN)  
**Team:** The Context Switchers  
**Language:** C  
**Architecture:** Client-Server with Replication  
**Key Technologies:** Multi-threading, Socket Programming, Distributed Systems

---

## ✨ Features Implemented

### Core Functionality (150 marks)
- ✅ **CREATE** - Create new files with ownership
- ✅ **READ** - Read file contents with permission checks
- ✅ **WRITE** - Sentence-level locked collaborative editing with word-level insertion
  - 0-based sentence indexing
  - 1-based word indexing within sentences
  - Delimiter handling (. ! ?) creates new sentences
  - Multiple insertions per WRITE session
- ✅ **DELETE** - Remove files (owner only)
- ✅ **VIEW** - List files with flexible viewing options
  - `VIEW` - User's accessible files
  - `VIEW -a` - All files in system
  - `VIEW -l` - Detailed view with metadata
  - `VIEW -al` - All files with full details
- ✅ **INFO** - Detailed file information (size, owner, word/char count, timestamps, access list)
- ✅ **LIST** - View all registered users
- ✅ **STREAM** - Real-time word-by-word content streaming (0.1s delay)
- ✅ **UNDO** - Revert last write operation (file-level, not user-specific)
- ✅ **ADDACCESS** - Grant read/write permissions
  - `-R` flag for read-only access
  - `-W` flag for read+write access
- ✅ **REMACCESS** - Revoke all access from user
- ✅ **EXEC** - Execute file contents as shell commands on Name Server

### System Requirements (40 marks)
- ✅ **Data Persistence** - Metadata and user data stored in JSON files
- ✅ **Access Control** - Owner-based permissions, read/write separation
- ✅ **Logging** - Comprehensive request/response logging with timestamps
- ✅ **Error Handling** - Universal error codes, clear error messages
- ✅ **Efficient Search** - Hashmap-based O(1) file/user lookups

### Bonus Features (50 marks)
- ✅ **Hierarchical Folders** (10pts) - CREATEFOLDER, MOVE, VIEWFOLDER
- ✅ **Checkpoints** (15pts) - CHECKPOINT, VIEWCHECKPOINT, REVERT, LISTCHECKPOINTS
- ✅ **Access Requests** (5pts) - REQUESTACCESS, VIEWREQUESTS, APPROVEREQUEST, DENYREQUEST
- ✅ **Fault Tolerance** (15pts) - Asynchronous replication, failure detection, automatic recovery
- ✅ **Enhanced Features** (5pts) - Beautiful CLI with colors, formatted output, user-friendly interface

### Advanced Capabilities
- 🔒 **Sentence-Level Locking** - Concurrent writes to different sentences
- 🔄 **Asynchronous Replication** - Non-blocking data redundancy
- 💾 **Automatic Failover** - Replica promotion on primary failure
- 📊 **Heartbeat Monitoring** - 30-second health checks, failure detection
- 🗂️ **Folder Hierarchy** - Nested directory structure with path resolution
- 📌 **Version Control** - Tag-based checkpoints for rollback
- 🔐 **Request Workflow** - Owner approval/denial for access requests

---

## 🏗️ System Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                        Clients (CLI)                        │
│                  alice, bob, carol, charlie                 │
└────────────┬──────────────┬──────────────┬──────────────────┘
             │              │              │
             ▼              ▼              ▼
    ┌────────────────────────────────────────────┐
    │         Name Server (Port 8000)            │
    │  - Metadata & Access Control               │
    │  - Storage Server Registry                 │
    │  - Replication Management                  │
    │  - Failure Detection & Failover            │
    │  - Request Approval System                 │
    └────────────┬───────────────────────────────┘
                 │
        ┌────────┴────────┐
        ▼                 ▼
┌──────────────────┐  ┌──────────────────┐
│ Storage Server 1 │  │ Storage Server 2 │
│   (Port 9001)    │  │   (Port 9002)    │
│ - File Storage   │  │ - File Storage   │
│ - Sentence Locks │  │ - Sentence Locks │
│ - Undo History   │  │ - Undo History   │
│ - Checkpoints    │  │ - Checkpoints    │
└──────────────────┘  └──────────────────┘
   Primary/Replica      Replica/Primary
```

### Components

**Name Server**
- Central coordinator managing metadata and file locations
- User authentication and access control
- Handles CREATE, DELETE, INFO, LIST, VIEW, EXEC
- Routes READ/WRITE/STREAM to appropriate storage servers
- Manages replication and failover
- Processes access request approvals

**Storage Server**  
- Stores actual file content in `data/` directory
- Implements sentence-level locking mechanism
- Maintains undo history per file
- Stores checkpoint versions
- Sends heartbeats to Name Server
- Supports replication from primary

**Client**
- Interactive command-line interface
- Connects to Name Server for coordination
- Direct socket connections to Storage Server for data operations
- Multi-user support (alice, bob, carol, charlie)

## 🚀 Quick Start

### Build the Project
```bash
make clean
make
```

### Start Servers
```bash
# Terminal 1: Name Server
./bin/nameserver 8000

# Terminal 2: Storage Server 1
./bin/storageserver 1 127.0.0.1 9001 127.0.0.1 8000

# Terminal 3: Storage Server 2 (for replication)
./bin/storageserver 127.0.0.1 9002 127.0.0.1 8000
```

### Use Client
```bash
./bin/client
```

## 📝 Command Reference

### VIEW [flags]
```bash
./bin/client alice VIEW       # User's files
./bin/client alice VIEW -a    # All files
./bin/client alice VIEW -l    # With details
./bin/client alice VIEW -al   # All with details
```

### CREATE / READ / DELETE
```bash
./bin/client alice CREATE file.txt
./bin/client alice READ file.txt
./bin/client alice DELETE file.txt
```

### WRITE (Interactive)

**Important: Indexing Convention**
- **Sentences**: Use 0-based indexing (first sentence = 0, second = 1, etc.)
- **Words**: Use 1-based indexing (first word = 1, second = 2, etc.)

```bash
./bin/client alice WRITE file.txt 0    # Edit sentence 0 (first sentence)
# Then enter word updates with 1-based word indices:
1 Hello      # Insert at position 1 (first word)
2 world.     # Insert at position 2 (second word)
3 This       # Insert at position 3 (third word)
4 is
5 e.g.
6 a
7 test.
ETIRW        # End write session
```

**Notes:**
- Words are inserted at the specified position, shifting existing words to the right
- Delimiters (. ! ?) in content create new sentences
- Each word insertion is independent within the same WRITE session

### INFO / UNDO
```bash
./bin/client alice INFO file.txt
./bin/client alice UNDO file.txt
```

### STREAM / LIST / EXEC
```bash
./bin/client alice STREAM file.txt
./bin/client alice LIST
./bin/client alice EXEC script.sh
```

### Access Control
```bash
./bin/client alice ADDACCESS -R file.txt bob  # Read only
./bin/client alice ADDACCESS -W file.txt bob  # Read + Write
./bin/client alice REMACCESS file.txt bob     # Remove access
```

### Hierarchical Folders (Bonus)
```bash
./bin/client alice CREATEFOLDER projects/docs
./bin/client alice MOVE file.txt projects/docs/
./bin/client alice VIEWFOLDER projects
```

### Checkpoints (Bonus) - Version Control
```bash
# Create a checkpoint (save current file state with a tag)
./bin/client alice CHECKPOINT file.txt v1.0

# List all checkpoints for a file
./bin/client alice LISTCHECKPOINTS file.txt

# View checkpoint content without modifying current file
./bin/client alice VIEWCHECKPOINT file.txt v1.0

# Revert file to a previous checkpoint
./bin/client alice REVERT file.txt v1.0
```

**Checkpoint Workflow Example:**
```bash
# 1. Create file and add content
CREATE myproject.txt
WRITE myproject.txt
# Enter: Initial version of my project
# Press Ctrl+D

# 2. Save first checkpoint
CHECKPOINT myproject.txt milestone1

# 3. Make changes
WRITE myproject.txt
# Enter: Added new features to the project
# Press Ctrl+D

# 4. Save second checkpoint
CHECKPOINT myproject.txt milestone2

# 5. Make more changes
WRITE myproject.txt
# Enter: Final version with bug fixes
# Press Ctrl+D

# 6. View all saved versions
LISTCHECKPOINTS myproject.txt
# Output shows: milestone1, milestone2 with timestamps

# 7. Compare versions
READ myproject.txt                      # Current version
VIEWCHECKPOINT myproject.txt milestone1 # First version
VIEWCHECKPOINT myproject.txt milestone2 # Second version

# 8. Rollback to previous version if needed
REVERT myproject.txt milestone1
READ myproject.txt  # Now shows first version content
```

### Access Requests (Bonus)
```bash
./bin/client bob REQUESTACCESS -R file.txt      # Request read access
./bin/client alice VIEWREQUESTS                 # View pending requests
./bin/client alice APPROVEREQUEST bob file.txt  # Approve request
./bin/client alice DENYREQUEST bob file.txt     # Deny request
```

## 🧪 Testing

### Automated Tests
```bash
# Clean restart servers first
pkill -f bin/nameserver; pkill -f bin/storageserver
rm -f metadata.json users.json folders.json nameserver.log storageserver.log
rm -rf data/* checkpoints/* history/*

# Start servers
./bin/nameserver &
sleep 2
./bin/storageserver store1 127.0.0.1 9001 127.0.0.1 8000 &
./bin/storageserver store2 127.0.0.1 9002 127.0.0.1 8000 &
sleep 2

# Run test scripts
./tests/quick_test.sh                    # Quick smoke tests
./tests/test_complete_system.sh          # Comprehensive tests
./tests/test_failover.sh                 # Fault tolerance tests
```

### Manual Testing - Checkpoint Functionality

**Test 1: Basic Checkpoint Creation**
```bash
./bin/client
CREATE test.txt
WRITE test.txt
# Enter: This is version 1
# Press Ctrl+D

CHECKPOINT test.txt v1
# Expected: ✓ Checkpoint 'v1' created successfully
```

**Test 2: List and View Checkpoints**
```bash
WRITE test.txt
# Enter: This is version 2
CHECKPOINT test.txt v2

LISTCHECKPOINTS test.txt
# Expected: Shows v1, v2 with timestamps

VIEWCHECKPOINT test.txt v1
# Expected: Shows "This is version 1"

READ test.txt
# Expected: Shows "This is version 2" (current version unchanged)
```

**Test 3: Revert to Checkpoint**
```bash
REVERT test.txt v1
READ test.txt
# Expected: Now shows "This is version 1"
```

**Test 4: Error Cases**
```bash
VIEWCHECKPOINT test.txt nonexistent
# Expected: ✗ Error: Checkpoint not found

LISTCHECKPOINTS nonexistent.txt
# Expected: ✗ Error: File not found
```

For comprehensive manual testing guide, see inline examples above and test the complete workflow.

### Manual Testing - Fault Tolerance
```bash
# Start servers, create file with replicas
# Kill primary storage server
# Read file - should automatically use replica
# Check nameserver.log for failure detection
```

## 🔑 Key Features

### Indexing Convention
**Important:** The system uses different indexing schemes for sentences and words:
- **Sentences**: 0-based indexing (sentence 0 = first sentence, sentence 1 = second, etc.)
- **Words**: 1-based indexing (word 1 = first word, word 2 = second, etc.)

Example:
```bash
WRITE file.txt 0      # Edit first sentence (0-based)
1 First               # Insert at word position 1 (1-based)
2 Second              # Insert at word position 2
ETIRW
```

### Sentence-Level Locking
- Multiple users edit different sentences concurrently
- Exclusive lock per sentence
- Held during entire WRITE session
- Auto-unlock on ETIRW

### Edge Case Handling  
```c
// Mid-word delimiters
"This is e.g. a test." → ["This is e.", "g.", " a test."]

// No-space delimiters
"Word!Another?" → ["Word!", "Another?"]

// Preserves exact spacing on rejoin
["This is e.", "g.", " a test."] → "This is e.g. a test."
```

### Access Control
- **Owner**: Full control (create, delete, manage access)
- **Read (-R)**: VIEW, READ, INFO, STREAM
- **Write (-W)**: Read + WRITE, UNDO
- **EXEC**: Requires read access

### Pending Edit Buffer (Write Flow)
1. **LOCK**: Create buffer from current sentence words
2. **UPDATE**: Modify words in buffer (stable indices)
3. **UPDATE**: Continue modifications...
4. **UNLOCK**: Atomic commit to file + save undo

This prevents mid-word delimiter issues during editing.

## 📁 Project Structure

```
course-project-the-context-switchers/
├── src_c/                     # C source files
│   ├── common.c               # JSON protocol, utilities
│   ├── nameserver.c           # Central coordinator
│   ├── storageserver.c        # File storage + locking
│   ├── client.c               # CLI interface
│   ├── logging.c              # Logging utilities
│   ├── hashmap.c              # Hash map implementation
│   └── cJSON.c                # JSON parser
├── include/                   # Header files
│   ├── common.h
│   ├── nameserver.h
│   ├── storageserver.h
│   ├── client.h
│   ├── logging.h
│   ├── hashmap.h
│   └── cJSON.h
├── bin/                       # Compiled binaries
│   ├── nameserver
│   ├── storageserver
│   └── client
├── build/                     # Object files (.o)
├── data/                      # File storage (runtime)
├── checkpoints/               # Checkpoint versions
├── history/                   # Undo history
├── metadata.json              # File metadata (runtime)
├── users.json                 # User registry (runtime)
├── folders.json               # Folder hierarchy (runtime)
├── Makefile                   # Build configuration
├── quick_test.sh              # Quick functional tests
├── test_complete_system.sh    # Full system tests
├── test_bonus_full.sh         # Bonus features tests
├── test_replication_fault_tolerance.sh  # Fault tolerance tests
├── DEMO_COMMANDS.md           # Step-by-step demo guide
├── MANUAL_TESTING_COMPLETE.txt  # Manual testing guide
├── BONUS_IMPLEMENTATION_SUMMARY.md  # Bonus features summary
├── DOCS++_ARCHITECTURE.md     # System architecture details
├── DOCS++_QUICK_REFERENCE.md  # Quick reference guide
└── README.md                  # This file
```

## 🔬 Implementation Details

### Protocol
- JSON over TCP with `\n` delimiters
- Persistent connections for WRITE sessions
- Single-request for other operations
- Uses cJSON library for JSON parsing

### Sentence Parsing
```c
// Split on EVERY . ! ? (even mid-word)
// Preserve spacing (including leading spaces)
char** split_sentences(const char* text, int* num_sentences);

// Concatenate without adding extra spaces
char* join_sentences(char** sentences, int num_sentences);
```

### Concurrency
- Multi-threaded server using pthread
- Dict-based O(1) lock operations
- Atomic commits on unlock
- Thread-safe data structures with mutexes

### Persistence
- Files: `data/` directory
- Checkpoints: `checkpoints/` directory
- Undo history: `history/` directory
- Metadata: `metadata.json` (access control, timestamps, replication info)
- Users: `users.json`
- Folders: `folders.json`

### Replication & Fault Tolerance
- **Asynchronous file replication** across storage servers
- **Heartbeat-based health monitoring** (every 5 seconds)
- **Fast failure detection** (15-second timeout, configurable)
- **Client-side failover** - tries replicas if primary fails
- **Automatic replica promotion** on primary failure
- **Recovery protocol** for returning servers
- **Metadata-driven replication** - replica info persisted in metadata.json

**How it Works:**
1. When a file is created, replicas are assigned to other storage servers
2. Storage servers send heartbeats every 5 seconds
3. NameServer detects failure if no heartbeat for 15 seconds
4. On read/write, client tries primary first, then falls back to replicas
5. Failed storage marked inactive; replicas promoted to primary
6. When storage recovers and reconnects, it's resynchronized automatically


  

## 🚧 Design Choices & Limitations

### Design Decisions
- **Name Server as Single Point**: Centralized coordination for consistency
- **Asynchronous Replication**: Non-blocking file copying for performance
- **Sentence-Level Granularity**: Balance between concurrency and complexity
- **cJSON Library**: Robust JSON parsing for protocol implementation
- **Fast Heartbeat Interval**: 5 seconds for quick failure detection (15s timeout)
- **Client-Side Failover**: Client tries replicas if primary unreachable
- **Metadata Persistence**: Replica information saved for recovery scenarios

### Known Limitations
- Name Server failure requires manual restart (by design - single coordinator)
- Undo history stored on storage servers (not replicated)
- No lock timeout mechanism (requires manual intervention for deadlocks)
- Maximum 10 storage servers supported
- Checkpoint storage on primary server only
- Replica sync is async (brief inconsistency window possible)




llm link-  https://gemini.google.com/share/a097ba6d50d9

## 👥 Authors

**The Context Switchers Team**  
OSN Course Project — Monsoon 2025

---

