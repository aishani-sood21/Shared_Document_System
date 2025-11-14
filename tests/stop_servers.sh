#!/bin/bash
echo "🛑 Stopping Docs++ servers..."
killall nameserver storageserver 2>/dev/null
sleep 1
if pgrep -x "nameserver" > /dev/null || pgrep -x "storageserver" > /dev/null; then
    echo "⚠️  Some processes still running, force killing..."
    killall -9 nameserver storageserver 2>/dev/null
fi
echo "✅ All servers stopped"
