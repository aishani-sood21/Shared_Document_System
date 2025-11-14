# Docs++ - Distributed Collaborative Document System

A distributed file system implemented in C with multi-client support, real-time collaboration, sentence-level locking, and fault tolerance.

## 🎯 Overview

Docs++ is a network file system (NFS) inspired distributed document editing platform built from scratch in C. It features a Name Server for coordination, multiple Storage Servers for data redundancy, and a CLI client for user interaction. The system supports collaborative editing with fine-grained locking, version control through checkpoints, hierarchical folder organization, and automatic failover for high availability.

**Course:** Operating Systems & Networks (OSN)  
**Language:** C  
**Architecture:** Client-Server with Replication  
**Key Features:** Multi-threading, Socket Programming, Distributed Systems

---

## ✨ Features Implemented

### Core Functionality (11 Commands)
- ✅ **CREATE** - Create new files with ownership
- ✅ **READ** - Read file contents with permission checks
- ✅ **WRITE** - Sentence-level locked collaborative editing
- ✅ **DELETE** - Remove files (owner only)
- ✅ **LIST** - View accessible files
- ✅ **VIEW** - Metadata viewer (-a all, -l long, -al combined)
- ✅ **INFO** - Detailed file information
- ✅ **STREAM** - Real-time word-by-word streaming
- ✅ **UNDO** - Revert last write operation
- ✅ **ADDACCESS** - Grant read/write permissions (-R/-W)
- ✅ **REMACCESS** - Revoke user access
- ✅ **EXEC** - Execute file contents on Name Server

### Bonus Features (45 Points)
- ✅ **Hierarchical Folders** (10pts) - CREATEFOLDER, MOVE, VIEWFOLDER
- ✅ **Checkpoints** (15pts) - CHECKPOINT, VIEWCHECKPOINT, REVERT, LISTCHECKPOINTS
- ✅ **Access Requests** (5pts) - REQUESTACCESS, VIEWREQUESTS, APPROVEREQUEST, DENYREQUEST
- ✅ **Fault Tolerance** (15pts) - Replication, failure detection, automatic recovery

### Advanced Capabilities
- 🔒 **Sentence-Level Locking** - Fine-grained concurrent access
- 🔄 **Asynchronous Replication** - Data redundancy across storage servers
- 💾 **Automatic Failover** - Replica promotion on primary failure
- 📊 **Heartbeat Monitoring** - Health tracking and failure detection
- 🗂️ **Folder Hierarchy** - Organize files in nested directories
- 📌 **Version Control** - Checkpoint system for version management
- 🔐 **Request-Based Access** - Owner approval workflow for file access

---

## 🏗️ System Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                        Clients (CLI)                         │
│                  alice, bob, carol, charlie                  │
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
./bin/storageserver 9001 127.0.0.1 8000

# Terminal 3: Storage Server 2 (for replication)
./bin/storageserver 9002 127.0.0.1 8000
```

### Use Client
```bash
./bin/client <username> <COMMAND> [args...]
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
```bash
./bin/client alice WRITE file.txt 0
# Then enter word updates:
0 Hello
1 world.
2 This
3 is
4 e.g.
5 a
6 test.
ETIRW
```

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

### Checkpoints (Bonus)
```bash
./bin/client alice CHECKPOINT file.txt v1.0
./bin/client alice LISTCHECKPOINTS file.txt
./bin/client alice VIEWCHECKPOINT file.txt v1.0
./bin/client alice REVERT file.txt v1.0
```

### Access Requests (Bonus)
```bash
./bin/client bob REQUESTACCESS -R file.txt      # Request read access
./bin/client alice VIEWREQUESTS                 # View pending requests
./bin/client alice APPROVEREQUEST bob file.txt  # Approve request
./bin/client alice DENYREQUEST bob file.txt     # Deny request
```

## 🧪 Testing

### Run All Tests
```bash
# Clean restart servers first
rm -f metadata.json users.json folders.json && rm -rf data/* checkpoints/* history/*
./bin/nameserver 8000 &
./bin/storageserver 9001 127.0.0.1 8000 &
./bin/storageserver 9002 127.0.0.1 8000 &
sleep 2

# Quick functional tests
./quick_test.sh

# Comprehensive system tests
./test_complete_system.sh

# Bonus features test
./test_bonus_full.sh

# Replication and fault tolerance test
./test_replication_fault_tolerance.sh
```

### Manual Testing
See `DEMO_COMMANDS.md` for step-by-step demonstration commands and `MANUAL_TESTING_COMPLETE.txt` for comprehensive manual testing guide.



## 🔑 Key Features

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
- Asynchronous file replication across storage servers
- Heartbeat-based health monitoring (every 5 seconds)
- Automatic failure detection with configurable thresholds
- Replica promotion on primary failure
- Recovery protocol for returning servers


  

## 🚧 Design Choices & Limitations

### Design Decisions
- **Name Server as Single Point**: Centralized coordination for consistency
- **Asynchronous Replication**: Non-blocking file copying for performance
- **Sentence-Level Granularity**: Balance between concurrency and complexity
- **cJSON Library**: Robust JSON parsing for protocol implementation
- **Heartbeat Interval**: 5 seconds for reasonable failure detection

### Known Limitations
- Name Server failure requires manual restart (by design)
- Undo history stored on storage servers (not replicated)
- No lock timeout mechanism (requires manual intervention)
- Maximum 10 storage servers supported
- Checkpoint storage on primary server only

## 👥 Authors

**The Context Switchers Team**  
OSN Course Project — Monsoon 2025

---

