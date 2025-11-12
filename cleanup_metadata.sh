#!/bin/bash

echo "════════════════════════════════════════════════════════════"
echo "  🧹 Metadata Cleanup Utility"
echo "════════════════════════════════════════════════════════════"
echo ""

# Check if metadata.json exists
if [ ! -f "metadata.json" ]; then
    echo "❌ metadata.json not found"
    exit 1
fi

# Check if data directory exists
if [ ! -d "data" ]; then
    echo "❌ data/ directory not found"
    exit 1
fi

echo "📊 Current Status:"
echo "   Files in data/:     $(ls -1 data/ | wc -l)"
echo "   Entries in metadata: $(cat metadata.json | python3 -c "import sys, json; print(len(json.load(sys.stdin)))" 2>/dev/null || echo "unknown")"
echo ""

# Backup metadata
echo "💾 Creating backup: metadata.json.backup"
cp metadata.json metadata.json.backup

echo ""
echo "🔍 Checking for inconsistencies..."
echo ""

# Python script to clean metadata
python3 << 'PYTHON_SCRIPT'
import json
import os

# Load metadata
with open('metadata.json', 'r') as f:
    metadata = json.load(f)

# Get actual files in data directory
actual_files = set(os.listdir('data'))

# Find files in metadata but not in data
ghost_files = []
for filename in list(metadata.keys()):
    if filename not in actual_files:
        ghost_files.append(filename)
        print(f"   ❌ Ghost entry: {filename} (in metadata but not in data/)")

# Find files in data but not in metadata
orphan_files = []
for filename in actual_files:
    if filename not in metadata:
        orphan_files.append(filename)
        print(f"   ⚠️  Orphan file: {filename} (in data/ but not in metadata)")

print()
print(f"Summary:")
print(f"   Ghost entries (will be removed): {len(ghost_files)}")
print(f"   Orphan files (need manual check): {len(orphan_files)}")
print()

if ghost_files:
    print("🗑️  Removing ghost entries from metadata...")
    for filename in ghost_files:
        del metadata[filename]
    
    # Save cleaned metadata
    with open('metadata.json', 'w') as f:
        json.dump(metadata, f, indent=2)
    
    print(f"✅ Removed {len(ghost_files)} ghost entries")
    print(f"✅ Metadata now has {len(metadata)} entries")
else:
    print("✅ No ghost entries found - metadata is clean!")

if orphan_files:
    print()
    print("⚠️  Warning: Found orphan files in data/")
    print("   These files exist but have no metadata.")
    print("   They should be deleted or you need to recreate them properly:")
    for f in orphan_files:
        print(f"      - {f}")

PYTHON_SCRIPT

echo ""
echo "════════════════════════════════════════════════════════════"
echo "  ✅ Cleanup Complete"
echo "════════════════════════════════════════════════════════════"
echo ""
echo "📊 New Status:"
echo "   Files in data/:     $(ls -1 data/ | wc -l)"
echo "   Entries in metadata: $(cat metadata.json | python3 -c "import sys, json; print(len(json.load(sys.stdin)))" 2>/dev/null || echo "unknown")"
echo ""
echo "💡 Backup saved as: metadata.json.backup"
echo ""
echo "To restore backup if needed:"
echo "   cp metadata.json.backup metadata.json"
echo ""
