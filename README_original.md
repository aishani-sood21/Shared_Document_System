# Docs++ — Collaborative Document System (OSN Course Project)

This repository contains a complete implementation of a simplified shared document system with NameServer, StorageServer, and Client components.

## System Architecture

The system consists of three main components:

1. **NameServer** (`src/nameserver.py`): Central coordinator managing metadata, access control, and file-to-storage mappings
2. **StorageServer** (`src/storageserver.py`): Stores file data, handles sentence-level locking, undo stacks, and streaming
3. **Client** (`src/client.py`): Command-line interface for user operations

## Quick Start

### 1. Start the NameServer

```bash
cd /path/to/course-project-the-context-switchers
PYTHONPATH="$PWD" python3 -m src.nameserver --host 127.0.0.1 --port 8000
```

### 2. Start one or more StorageServers

```bash
PYTHONPATH="$PWD" python3 -m src.storageserver --host 127.0.0.1 --port 9000 --ns-host 127.0.0.1 --ns-port 8000
```

### 3. Run Client Commands

```bash
PYTHONPATH="$PWD" python3 -m src.client <username> <COMMAND> [args...]
```

## Supported Commands

### VIEW - List files
```bash
python3 -m src.client alice VIEW           # List files alice can access
python3 -m src.client alice VIEW -a        # List all files in system
python3 -m src.client alice VIEW -l        # Detailed listing with metadata
python3 -m src.client alice VIEW -al       # All files with details
```

### CREATE - Create a file
```bash
python3 -m src.client alice CREATE myfile.txt
```

### READ - Read file content
```bash
python3 -m src.client alice READ myfile.txt
```

### WRITE - Edit file at word level
```bash
python3 -m src.client alice WRITE myfile.txt 0
# Then enter word updates:
0 Hello
1 world.
2 This
3 is
4 great!
ETIRW
```

**Important**: Content containing `.`, `!`, or `?` creates new sentences. Sentence indices update after each WRITE.

### UNDO - Revert last change
```bash
python3 -m src.client alice UNDO myfile.txt
```

### INFO - Get file metadata
```bash
python3 -m src.client alice INFO myfile.txt
```

### DELETE - Delete a file (owner only)
```bash
python3 -m src.client alice DELETE myfile.txt
```

### STREAM - Stream content word-by-word
```bash
python3 -m src.client alice STREAM myfile.txt
```

### LIST - List all users
```bash
python3 -m src.client alice LIST
```

### ADDACCESS - Grant access (owner only)
```bash
python3 -m src.client alice ADDACCESS -R myfile.txt bob    # Read access
python3 -m src.client alice ADDACCESS -W myfile.txt bob    # Write access
```

### REMACCESS - Remove access (owner only)
```bash
python3 -m src.client alice REMACCESS myfile.txt bob
```

### EXEC - Execute file as shell script
```bash
python3 -m src.client alice EXEC script.sh
```

**Note**: Execution happens on the NameServer; output is piped to client.

## Features Implemented

✅ **[10 marks]** VIEW with -a and -l flags  
✅ **[10 marks]** READ file content  
✅ **[10 marks]** CREATE files  
✅ **[30 marks]** WRITE with sentence-level locking, word-level updates, and sentence splitting on delimiters  
✅ **[15 marks]** UNDO with file-specific history  
✅ **[10 marks]** INFO with comprehensive metadata  
✅ **[10 marks]** DELETE with access control  
✅ **[15 marks]** STREAM with 0.1s delay and disconnect handling  
✅ **[10 marks]** LIST users  
✅ **[15 marks]** ADDACCESS / REMACCESS with read/write permissions  
✅ **[15 marks]** EXEC on NameServer with output piping  

### Additional Features

- **Sentence-level locking**: Multiple users can edit different sentences concurrently
- **Concurrent access**: ThreadingTCPServer handles multiple clients simultaneously
- **Access control**: Owner, read, and write permissions enforced
- **Metadata tracking**: Word count, character count, timestamps auto-updated
- **Persistent state**: Metadata saved to `metadata.json`
- **Error handling**: Graceful handling of disconnects, permission errors, lock conflicts

## Testing

Run the comprehensive test suite:

```bash
bash test_all.sh
```

## Default Users

The system comes with three default users: `alice`, `bob`, `carol`

## Implementation Notes

- **Sentence delimiters**: Every `.`, `!`, or `?` is a sentence delimiter (even in "e.g." or "Umm...")
- **Word indexing**: Words can be appended by using indices beyond current length
- **Storage protocol**: Uses JSON-over-TCP with newline delimiters
- **Undo stack**: Maintained per-file in StorageServer memory
- **Metadata sync**: StorageServer updates NameServer metadata after WRITE/UNDO

## File Structure

```
.
├── src/
│   ├── __init__.py
│   ├── common.py          # Shared utilities (JSON protocol, sentence splitting)
│   ├── nameserver.py      # NameServer implementation
│   ├── storageserver.py   # StorageServer implementation
│   └── client.py          # Client CLI implementation
├── data/                  # Storage server file storage
├── metadata.json          # NameServer metadata (auto-generated)
├── users.json             # User list (auto-generated)
├── test_all.sh            # Comprehensive test script
└── README.md              # This file
```

## Architecture Highlights

- **NameServer**: Single-threaded coordinator, assigns files to first registered StorageServer
- **StorageServer**: Multi-threaded, handles persistent connections for WRITE operations
- **Client**: Stateless, connects to NameServer for metadata, then StorageServer for data operations
- **Access Control**: Enforced at NameServer level; StorageServer trusts NameServer decisions
- **EXEC**: Runs on NameServer using `subprocess` with 30s timeout

## Known Limitations

- Single NameServer (failure means system down - as per spec)
- Files assigned to first StorageServer only (no load balancing/replication)
- Undo stack stored in memory (lost on StorageServer restart)
- Sentence locks stored in memory (released on disconnect or server restart)

## Authors

OSN Course Project - Part 1  
Team: The Context Switchers