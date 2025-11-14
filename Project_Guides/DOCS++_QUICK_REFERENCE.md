# Docs++ Quick Reference Guide

## 🚀 Quick Start (30 seconds)

```bash
# 1. Build
make clean && make

# 2. Start servers
./bin/nameserver 8000 &
sleep 1
./bin/storageserver store1 127.0.0.1 9001 127.0.0.1 8000 &
sleep 2

# 3. Use client
./bin/client alice
```

## 📝 Command Cheat Sheet

### Basic Operations
```bash
CREATE filename.txt              # Create file
READ filename.txt                # Display content
DELETE filename.txt              # Remove file
INFO filename.txt                # Show metadata
```

### Viewing Files
```bash
VIEW                             # Your files
VIEW -a                          # All files
VIEW -l                          # Detailed view
VIEW -al                         # All files, detailed
```

### Editing
```bash
WRITE filename.txt 0             # Edit sentence 0
  0 New                          # Update word 0
  1 content                      # Update word 1
  ETIRW                          # Save and exit

UNDO filename.txt                # Revert last change
```

### Access Control
```bash
LIST                             # Show all users
ADDACCESS -R file.txt bob        # Grant read access
ADDACCESS -W file.txt carol      # Grant write access
REMACCESS file.txt bob           # Remove access
```

### Folders (Bonus)
```bash
CREATEFOLDER /projects           # Create folder
MOVE file.txt /projects          # Move to folder
VIEWFOLDER /projects             # View contents
```

### Checkpoints (Bonus)
```bash
CHECKPOINT file.txt v1           # Create checkpoint
LISTCHECKPOINTS file.txt         # List all checkpoints
VIEWCHECKPOINT file.txt v1       # View checkpoint
REVERT file.txt v1               # Restore checkpoint
```

### Other
```bash
STREAM filename.txt              # Word-by-word display
EXEC script.sh                   # Execute script
help                             # Show all commands
exit                             # Quit client
```

## 🔑 Permission Matrix

| Command | Owner | Write (-W) | Read (-R) |
|---------|-------|------------|-----------|
| CREATE | ✓ | - | - |
| READ | ✓ | ✓ | ✓ |
| WRITE | ✓ | ✓ | ✗ |
| UNDO | ✓ | ✓ | ✗ |
| DELETE | ✓ | ✗ | ✗ |
| INFO | ✓ | ✓ | ✓ |
| STREAM | ✓ | ✓ | ✓ |
| ADDACCESS | ✓ | ✗ | ✗ |
| REMACCESS | ✓ | ✗ | ✗ |
| CHECKPOINT | ✓ | ✓ | ✗ |
| REVERT | ✓ | ✓ | ✗ |
| VIEW* | ✓ | ✓ | ✓ |
| EXEC | ✓ | ✓ | ✓ |

## 🐛 Quick Troubleshooting

| Error | Solution |
|-------|----------|
| Connection refused | Start nameserver: `./bin/nameserver 8000 &` |
| No storage registered | Start storage: `./bin/storageserver store1 127.0.0.1 9001 127.0.0.1 8000 &` |
| Permission denied | Get access from owner via ADDACCESS |
| Sentence locked | Wait or edit different sentence |
| File not found | Check with `VIEW -a` |

## 📊 Server Parameters

### Name Server
```bash
./bin/nameserver <port>
# Example: ./bin/nameserver 8000
```

### Storage Server
```bash
./bin/storageserver <storage_id> <host> <port> <ns_host> <ns_port>
# Example: ./bin/storageserver store1 127.0.0.1 9001 127.0.0.1 8000
```

### Client
```bash
./bin/client <username>
# Example: ./bin/client alice
```

## 🔄 Typical Workflows

### Creating and Sharing a File
```bash
# User Alice:
CREATE project.txt
ADDACCESS -R project.txt bob
ADDACCESS -W project.txt carol

# User Bob (can read):
READ project.txt
INFO project.txt

# User Carol (can write):
WRITE project.txt 0
  0 Updated
  ETIRW
```

### Using Checkpoints
```bash
# Create initial version
CREATE document.txt
CHECKPOINT document.txt v1.0

# Make changes
WRITE document.txt 0
  ...changes...
  ETIRW

# Save another version
CHECKPOINT document.txt v2.0

# Compare versions
VIEWCHECKPOINT document.txt v1.0
VIEWCHECKPOINT document.txt v2.0

# Revert if needed
REVERT document.txt v1.0
```

### Organizing with Folders
```bash
# Create folder structure
CREATEFOLDER /projects
CREATEFOLDER /projects/active
CREATEFOLDER /projects/archive

# Organize files
CREATE draft.txt
MOVE draft.txt /projects/active

# Browse
VIEWFOLDER /projects
VIEWFOLDER /projects/active
```

## 💡 Pro Tips

1. **Always finish WRITE with ETIRW** - Changes aren't saved until you do
2. **Create checkpoints before major edits** - Easy rollback if needed
3. **Use folders for organization** - Hierarchical structure keeps things clean
4. **Check INFO before operations** - Know your permissions
5. **Use UNDO liberally** - Easy to revert mistakes
6. **Grant minimal permissions** - Use -R unless -W is needed
7. **STREAM for large files** - Better than READ for long documents
8. **Name checkpoints meaningfully** - "v1.0" better than "checkpoint1"

## 📈 Performance Notes

- Lock operations: O(1)
- File lookups: O(1)
- Unlimited concurrent clients (system resource limited)
- Word-by-word streaming: 0.1s per word
- Sentence parsing: O(n) where n = text length

## 🔧 Maintenance Commands

```bash
# Clean restart
pkill nameserver storageserver
rm -f metadata.json users.json folders.json
rm -rf data/* checkpoints/* history/*
make clean && make

# Check running processes
ps aux | grep -E '(nameserver|storageserver)'

# View logs
tail -f nameserver.log
tail -f storageserver.log

# Kill servers
pkill -9 nameserver
pkill -9 storageserver
```

## 📞 Quick Help

```bash
# In client
> help

# View this guide
cat DOCS++_QUICK_REFERENCE.md

# Full documentation
cat DOCS++_README.md
```

---

*For detailed information, see DOCS++_README.md*
