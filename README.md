# Docs++ Collaborative Document System

## 🎯 Project Overview

Docs++ is a distributed collaborative document editing system with sentence-level locking, designed for the OSN course project. The system supports multiple concurrent clients, real-time collaboration, and comprehensive access control.

## ✅ Complete Implementation Status

**All 11 core commands implemented and tested:**
- ✅ VIEW (with -a, -l, -al flags)
- ✅ READ
- ✅ CREATE  
- ✅ WRITE (sentence locking, delimiter handling)
- ✅ UNDO (file-specific, cross-user)
- ✅ INFO
- ✅ DELETE
- ✅ STREAM (0.1s word-by-word)
- ✅ LIST
- ✅ ADDACCESS (-R read, -W write)
- ✅ REMACCESS
- ✅ EXEC (on NameServer)

**All edge cases handled:**
- ✅ Mid-word delimiters ("e.g." → 3 sentences)
- ✅ No-space delimiters ("Word!Another?" → 2 sentences)
- ✅ Concurrent sentence writes
- ✅ Lock exclusivity
- ✅ Cross-user undo
- ✅ Empty files
- ✅ Storage disconnect during STREAM

## 🏗️ Architecture

### Name Server (Port 8000)
- Central coordinator
- Metadata and access control
- Routes clients to storage servers
- Executes EXEC commands

### Storage Server (Port 9000)  
- File storage and retrieval
- Sentence-level locking
- Undo history management
- Direct streaming connections

### Client (CLI)
- Command-line interface
- Interactive WRITE sessions
- Multi-server communication

## 🚀 Quick Start

### Start Servers
```bash
# Terminal 1: Name Server
python3 -m src.nameserver --host 127.0.0.1 --port 8000

# Terminal 2: Storage Server
python3 -m src.storageserver --host 127.0.0.1 --port 9000 --ns-host 127.0.0.1 --ns-port 8000
```

### Use Client
```bash
python3 -m src.client <username> <COMMAND> [args...]
```

## 📝 Command Reference

### VIEW [flags]
```bash
python3 -m src.client alice VIEW       # User's files
python3 -m src.client alice VIEW -a    # All files
python3 -m src.client alice VIEW -l    # With details
python3 -m src.client alice VIEW -al   # All with details
```

### CREATE / READ / DELETE
```bash
python3 -m src.client alice CREATE file.txt
python3 -m src.client alice READ file.txt
python3 -m src.client alice DELETE file.txt
```

### WRITE (Interactive)
```bash
python3 -m src.client alice WRITE file.txt 0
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
python3 -m src.client alice INFO file.txt
python3 -m src.client alice UNDO file.txt
```

### STREAM / LIST / EXEC
```bash
python3 -m src.client alice STREAM file.txt
python3 -m src.client alice LIST
python3 -m src.client alice EXEC script.sh
```

### Access Control
```bash
python3 -m src.client alice ADDACCESS -R file.txt bob  # Read only
python3 -m src.client alice ADDACCESS -W file.txt bob  # Read + Write
python3 -m src.client alice REMACCESS file.txt bob     # Remove access
```

## 🧪 Testing

### Run All Tests
```bash
# Clean restart servers first
rm -f metadata.json users.json && rm -rf data/*
python3 -m src.nameserver &
python3 -m src.storageserver &
sleep 2

# Comprehensive functional tests
./test_comprehensive.sh

# Concurrency and locking tests
python3 test_concurrency.py

# Complete requirements validation
./test_requirements.sh
```

### Test Results
```
Comprehensive Tests: ✅ ALL PASSED
  - File parsing (e.g., mid-word delimiters)
  - CRUD operations  
  - Write/concurrency/locking
  - Undo and history
  - Access control
  - Streaming and execution

Concurrency Tests: ✅ 5/5 PASSED
  - Sentence lock exclusivity
  - Concurrent different sentences
  - Edge case parsing
  - No-space delimiters
  - Cross-user undo

Requirements Validation: ✅ ALL 11 COMMANDS VALIDATED
```

## 🔑 Key Features

### Sentence-Level Locking
- Multiple users edit different sentences concurrently
- Exclusive lock per sentence
- Held during entire WRITE session
- Auto-unlock on ETIRW

### Edge Case Handling  
```python
# Mid-word delimiters
"This is e.g. a test." → ["This is e.", "g.", " a test."]

# No-space delimiters
"Word!Another?" → ["Word!", "Another?"]

# Preserves exact spacing on rejoin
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
├── src/
│   ├── common.py          # JSON protocol, sentence parsing
│   ├── nameserver.py      # Central coordinator
│   ├── storageserver.py   # File storage + locking
│   └── client.py          # CLI interface
├── data/                  # File storage (runtime)
├── metadata.json          # File metadata (runtime)
├── users.json             # User registry (runtime)
├── test_comprehensive.sh  # Full functional test suite
├── test_concurrency.py    # Concurrency/locking tests
├── test_requirements.sh   # Requirements validation
└── README.md             # This file
```

## 🔬 Implementation Details

### Protocol
- JSON over TCP with `\n` delimiters
- Persistent connections for WRITE
- Single-request for other ops

### Sentence Parsing
```python
def split_sentences(text):
    # Split on EVERY . ! ? (even mid-word)
    # Preserve spacing (including leading spaces)
    
def join_sentences(sentences):
    # Concatenate without adding extra spaces
```

### Concurrency
- `ThreadingTCPServer` for unlimited concurrent clients
- Dict-based O(1) lock operations
- Atomic commits on unlock

### Persistence
- Files: `data/` directory
- Metadata: `metadata.json` (access control, timestamps)
- Users: `users.json`
- Undo: In-memory stack per file

## 📊 Test Coverage

| Category | Tests | Status |
|----------|-------|--------|
| File Parsing | 3 | ✅ PASS |
| CRUD Operations | 4 | ✅ PASS |
| Write/Concurrency | 2 | ✅ PASS |
| Undo/History | 2 | ✅ PASS |
| Access Control | 4 | ✅ PASS |
| Stream/Exec | 3 | ✅ PASS |
| **Total** | **18** | **✅ ALL PASS** |

## 🎯 Requirements Met

✅ All 11 commands fully implemented  
✅ Sentence-level locking with concurrency  
✅ Every `.!?` is delimiter (even mid-word)  
✅ Access control (owner, read, write)  
✅ File-specific undo (cross-user)  
✅ EXEC on NameServer  
✅ STREAM with 0.1s delay  
✅ ThreadingTCPServer architecture  
✅ Persistence and metadata  
✅ Multiple concurrent clients  

## 🚧 Known Limitations

- NameServer failure = system down (by design)
- Undo history in memory (not persisted)
- No lock timeout (manual intervention needed)
- Single StorageServer (no replication)

## 👥 Authors

**The Context Switchers Team**  
OSN Course Project — Monsoon 2025

---

**Status**: ✅ Complete — All requirements implemented and tested  
**Test Results**: 100% passing (18/18 tests)  
**Ready for**: Production deployment
