# Docs++ System Architecture Diagrams

## 1. High-Level System Architecture

```
                     ┌─────────────────────────────────────────┐
                     │         Docs++ System                   │
                     └─────────────────────────────────────────┘
                                       │
                                       │
        ┌──────────────────────────────┼──────────────────────────────┐
        │                              │                              │
        │                              │                              │
   ┌────▼────┐                    ┌────▼────┐                    ┌────▼────┐
   │ Client  │                    │ Client  │                    │ Client  │
   │ (alice) │                    │  (bob)  │                    │ (carol) │
   └────┬────┘                    └────┬────┘                    └────┬────┘
        │                              │                              │
        │         TCP/IP Connections   │                              │
        └──────────────┬───────────────┴──────────────────────────────┘
                       │
                       │
                  ┌────▼─────┐
                  │   Name   │
                  │  Server  │
                  │  :8000   │
                  │          │
                  │ • Metadata
                  │ • Access Control
                  │ • Routing
                  │ • Folders
                  │ • Checkpoints Index
                  └────┬─────┘
                       │
                       │ Routes requests to
                       │
            ┌──────────┼──────────┐
            │          │          │
       ┌────▼───┐ ┌────▼───┐ ┌────▼───┐
       │Storage │ │Storage │ │Storage │
       │Server 1│ │Server 2│ │Server 3│
       │  :9001 │ │  :9002 │ │  :9003 │
       │        │ │        │ │        │
       │• Files │ │• Files │ │• Files │
       │• Locks │ │• Locks │ │• Locks │
       │• Undo  │ │• Undo  │ │• Undo  │
       │• Check │ │• Check │ │• Check │
       └────────┘ └────────┘ └────────┘
```

## 2. Component Interaction Flow

### 2.1 File Read Operation

```
   Client                 NameServer              StorageServer
     │                        │                        │
     ├─── READ file.txt ─────>│                        │
     │                        │                        │
     │                        ├─ Check permissions    │
     │                        ├─ Get storage location │
     │                        │                        │
     │<── Storage Info ────────┤                        │
     │    (host, port)        │                        │
     │                        │                        │
     ├─────── READ file.txt ──────────────────────────>│
     │                        │                        │
     │                        │     ├─ Read from disk │
     │                        │     ├─ Return content │
     │                        │                        │
     │<────── File Content ─────────────────────────────┤
     │                        │                        │
```

### 2.2 File Write Operation with Locking

```
   Client                 NameServer              StorageServer
     │                        │                        │
     ├─ WRITE file.txt 0 ───>│                        │
     │                        │                        │
     │                        ├─ Check write perm     │
     │                        ├─ Get storage location │
     │                        │                        │
     │<── Storage Info ────────┤                        │
     │                        │                        │
     │                        │                        │
     ├───── LOCK_SENTENCE 0 ──────────────────────────>│
     │                        │                        │
     │                        │     ├─ Check if locked
     │                        │     ├─ Acquire lock   │
     │                        │     ├─ Create buffer  │
     │                        │                        │
     │<──── Current Words ──────────────────────────────┤
     │                        │                        │
     │                        │                        │
     ├───── UPDATE_WORD 0 ────────────────────────────>│
     │                        │     ├─ Modify buffer  │
     │<──── OK ─────────────────────────────────────────┤
     │                        │                        │
     ├───── UPDATE_WORD 1 ────────────────────────────>│
     │                        │     ├─ Modify buffer  │
     │<──── OK ─────────────────────────────────────────┤
     │                        │                        │
     │      ... more updates ...                       │
     │                        │                        │
     ├───── UNLOCK_SENTENCE 0 ────────────────────────>│
     │                        │                        │
     │                        │     ├─ Save to undo   │
     │                        │     ├─ Commit buffer  │
     │                        │     ├─ Release lock   │
     │                        │                        │
     │<──── Success ────────────────────────────────────┤
     │                        │                        │
```

### 2.3 Checkpoint Creation and Revert

```
   Client                 NameServer              StorageServer
     │                        │                        │
     ├─ CHECKPOINT file v1 ─>│                        │
     │                        │                        │
     │                        ├─ Check write perm     │
     │                        ├─ Store metadata (tag) │
     │                        │                        │
     │                        ├── Forward request ────>│
     │                        │                        │
     │                        │     ├─ Read file      │
     │                        │     ├─ Save to        │
     │                        │     │  checkpoints/   │
     │                        │     │  file/v1        │
     │                        │                        │
     │                        │<─── Success ───────────┤
     │<─── Success ───────────┤                        │
     │                        │                        │
     │                        │                        │
     ├─ REVERT file v1 ─────>│                        │
     │                        │                        │
     │                        ├── Forward request ────>│
     │                        │                        │
     │                        │     ├─ Read checkpoint│
     │                        │     ├─ Save current   │
     │                        │     │  to undo        │
     │                        │     ├─ Restore from   │
     │                        │     │  checkpoint     │
     │                        │                        │
     │                        │<─── Success ───────────┤
     │<─── Success ───────────┤                        │
     │                        │                        │
```

## 3. Data Structure Layout

### 3.1 NameServer Data Structures

```
NameServer
├── metadata: HashMap<filename, FileMetadata>
│   └── FileMetadata
│       ├── filename: string
│       ├── owner: string
│       ├── storage: StorageInfo*
│       ├── access: HashMap<username, permissions[2]>
│       ├── folder: string ("/projects/docs")
│       ├── checkpoints: HashMap<tag, timestamp>
│       ├── word_count: int
│       ├── char_count: int
│       ├── last_access: time_t
│       └── last_modified: time_t
│
├── folders: HashMap<foldername, FolderMetadata>
│   └── FolderMetadata
│       ├── foldername: string
│       ├── owner: string
│       ├── parent: string (NULL for root)
│       └── created: time_t
│
├── storages: HashMap<storage_id, StorageInfo>
│   └── StorageInfo
│       ├── id: string
│       ├── host: string
│       └── port: int
│
├── file_index: HashMap<filename, storage_id>
├── users: HashMap<username, 1>
└── lock: pthread_mutex_t
```

### 3.2 StorageServer Data Structures

```
StorageServer
├── locks: HashMap<filename, HashMap<sentence_id, SentenceLock>>
│   └── SentenceLock
│       ├── username: string
│       └── locked: bool
│
├── undo_stack: HashMap<filename, UndoNode*>
│   └── UndoNode (linked list)
│       ├── content: string
│       └── next: UndoNode*
│
├── pending_edits: HashMap<filename, HashMap<sentence_id, PendingEdit>>
│   └── PendingEdit
│       ├── words: StringArray
│       └── leading: int
│
└── lock: pthread_mutex_t
```

### 3.3 File System Layout

```
Root Directory
├── bin/
│   ├── nameserver
│   ├── storageserver
│   └── client
│
├── data/                    ← Actual file content
│   ├── demo.txt
│   ├── myfile.txt
│   └── ...
│
├── checkpoints/             ← Checkpoint storage
│   ├── demo.txt/
│   │   ├── v1.0
│   │   ├── v2.0
│   │   └── stable
│   └── myfile.txt/
│       └── backup
│
├── history/                 ← Historical data
│
├── metadata.json            ← File metadata
│   {
│     "demo.txt": {
│       "owner": "alice",
│       "folder": "/projects",
│       "checkpoints": {
│         "v1": 1731621600
│       }
│     }
│   }
│
├── folders.json             ← Folder hierarchy
│   {
│     "/projects": {
│       "owner": "alice",
│       "parent": null
│     },
│     "/projects/docs": {
│       "owner": "alice",
│       "parent": "/projects"
│     }
│   }
│
└── users.json               ← User registry
    ["alice", "bob", "carol"]
```

## 4. Sentence Locking Visualization

### Scenario: Multiple Users Editing Same File

```
File: "First sentence. Second sentence. Third sentence."
       [Sentence 0]    [Sentence 1]      [Sentence 2]

Time: T0
├── Alice: WRITE file.txt 0
│   └── Status: ✓ Locked sentence 0
├── Bob: WRITE file.txt 1
│   └── Status: ✓ Locked sentence 1 (concurrent)
└── Carol: WRITE file.txt 0
    └── Status: ✗ BLOCKED (locked by Alice)

Time: T1
├── Alice: Editing sentence 0...
├── Bob: Editing sentence 1...
└── Carol: Waiting...

Time: T2
├── Alice: ETIRW (unlocks sentence 0)
├── Bob: Still editing sentence 1
└── Carol: Now can lock sentence 0 ✓

Lock Table:
┌───────────┬──────────┬──────────┐
│ Sentence  │ Locked   │ By User  │
├───────────┼──────────┼──────────┤
│    0      │   No     │   -      │
│    1      │   Yes    │   Bob    │
│    2      │   No     │   -      │
└───────────┴──────────┴──────────┘
```

## 5. Checkpoint System Visualization

```
Timeline of File "document.txt":

Creation
   │
   ├─── Edit 1: "Initial content"
   │    └─── CHECKPOINT v1.0
   │         │
   │    ┌────▼────┐
   │    │  v1.0   │ ← Stored in checkpoints/document.txt/v1.0
   │    └─────────┘
   │
   ├─── Edit 2: "Added paragraph"
   │    └─── CHECKPOINT v2.0
   │         │
   │    ┌────▼────┐
   │    │  v2.0   │ ← Stored in checkpoints/document.txt/v2.0
   │    └─────────┘
   │
   ├─── Edit 3: "Major refactor"
   │
   ├─── REVERT v2.0
   │    │
   │    ├─ Current content saved to undo
   │    └─ Restore from checkpoints/document.txt/v2.0
   │
   └─── Current: "Added paragraph" (reverted to v2.0)

Checkpoint Storage:
checkpoints/
└── document.txt/
    ├── v1.0         ← "Initial content"
    ├── v2.0         ← "Added paragraph"
    └── backup       ← User-defined checkpoint
```

## 6. Folder Hierarchy Visualization

```
Folder Structure Example:

/  (root)
├── demo.txt
├── /projects
│   ├── design.txt
│   ├── /docs
│   │   ├── spec.txt
│   │   └── api.txt
│   └── /active
│       ├── feature.txt
│       └── /frontend
│           └── ui.txt
└── /work
    ├── report.txt
    └── /archive
        └── old.txt

Metadata Representation:
{
  "demo.txt": { "folder": "/" },
  "design.txt": { "folder": "/projects" },
  "spec.txt": { "folder": "/projects/docs" },
  "ui.txt": { "folder": "/projects/active/frontend" }
}

Folder Relationships:
{
  "/projects": { "parent": null },
  "/projects/docs": { "parent": "/projects" },
  "/projects/active": { "parent": "/projects" },
  "/projects/active/frontend": { "parent": "/projects/active" }
}
```

## 7. Access Control Matrix

```
File: myfile.txt (Owner: alice)

Access Control List:
┌──────────┬──────┬───────┬──────────────────────────┐
│   User   │ Read │ Write │  Allowed Operations      │
├──────────┼──────┼───────┼──────────────────────────┤
│  alice   │  ✓   │   ✓   │  All (owner)             │
│  bob     │  ✓   │   ✗   │  VIEW, READ, INFO        │
│  carol   │  ✓   │   ✓   │  VIEW, READ, WRITE, UNDO │
│  dave    │  ✗   │   ✗   │  None (no access)        │
└──────────┴──────┴───────┴──────────────────────────┘

Permission Inheritance:
Owner ──> Can do everything
  │
Write ──> Read + WRITE + UNDO + CHECKPOINT + REVERT
  │
Read ──> VIEW + READ + INFO + STREAM + VIEWCHECKPOINT
  │
None ──> No access to file
```

## 8. Thread Architecture

```
NameServer Thread Model:

Main Thread
   │
   ├─── Listen on port 8000
   │
   └─── On client connection:
        └─── spawn new thread ──> Handle Client Request
             ├─ Parse JSON
             ├─ Route to handler
             ├─ Access metadata (with mutex)
             ├─ Send response
             └─ Thread exits

StorageServer Thread Model:

Main Thread
   │
   ├─── Register with NameServer
   ├─── Listen on port 9001
   │
   └─── On client connection:
        └─── spawn new thread ──> Handle Client Request
             ├─ Parse JSON
             ├─ Route to handler
             ├─ File operations (with mutex)
             ├─ Lock management
             ├─ Send response
             └─ Thread exits

Concurrent Access Example:
        Thread 1          Thread 2          Thread 3
           │                 │                 │
           ├─ WRITE s0       ├─ WRITE s1       ├─ READ
           │                 │                 │
        mutex_lock        mutex_lock       mutex_lock
           │                 │                 │
        locks[f][0]       locks[f][1]       read file
           │                 │                 │
        mutex_unlock      mutex_unlock     mutex_unlock
           │                 │                 │
        Edit...           Edit...          Display
           │                 │                 │
```

## 9. Error Handling Flow

```
Request Processing:

Client Request
    │
    ├─── Parse JSON
    │    ├─ Success ─> Continue
    │    └─ Failure ─> Error: Invalid JSON
    │
    ├─── Validate Action
    │    ├─ Known action ─> Continue
    │    └─ Unknown ─> Error: Invalid Action
    │
    ├─── Check Parameters
    │    ├─ All present ─> Continue
    │    └─ Missing ─> Error: Missing Parameter
    │
    ├─── Authenticate User
    │    ├─ Valid user ─> Continue
    │    └─ Unknown ─> Error: Invalid Username
    │
    ├─── Check Permissions
    │    ├─ Has access ─> Continue
    │    └─ No access ─> Error: Permission Denied
    │
    ├─── Execute Operation
    │    ├─ Success ─> Return result
    │    └─ Failure ─> Error: Specific error
    │
    └─── Send Response
         ├─ status: "ok" / "error"
         ├─ error_code: number
         └─ reason: string (if error)
```

---

*These diagrams illustrate the internal workings of the Docs++ system*  
*For detailed implementation, see DOCS++_README.md*
