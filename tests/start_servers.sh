#!/bin/bash

# Interactive testing helper
# This script starts servers and provides an interactive client

echo "=========================================="
echo "  Interactive WRITE Testing Helper"
echo "=========================================="
echo ""

# Stop any existing servers
echo "Stopping any existing servers..."
bash tests/stop_servers.sh 2>/dev/null
sleep 1

# Start nameserver
echo "Starting nameserver..."
./bin/nameserver > nameserver.log 2>&1 &
NS_PID=$!
sleep 2

# Check if nameserver started
if ! kill -0 $NS_PID 2>/dev/null; then
    echo "❌ Failed to start nameserver"
    exit 1
fi
echo "✅ Nameserver started (PID: $NS_PID)"

# Start storage server
echo "Starting storage server..."
./bin/storageserver 8001 /tmp/ss1 > storageserver.log 2>&1 &
SS_PID=$!
sleep 2

# Check if storage server started
if ! kill -0 $SS_PID 2>/dev/null; then
    echo "❌ Failed to start storage server"
    kill $NS_PID 2>/dev/null
    exit 1
fi
echo "✅ Storage server started (PID: $SS_PID)"

echo ""
echo "=========================================="
echo "  Servers are running!"
echo "=========================================="
echo "Nameserver: PID $NS_PID, logs in nameserver.log"
echo "StorageServer: PID $SS_PID, logs in storageserver.log"
echo ""
echo "Press Ctrl+C to stop servers when done"
echo "=========================================="
echo ""

# Function to cleanup on exit
cleanup() {
    echo ""
    echo "Stopping servers..."
    kill $NS_PID $SS_PID 2>/dev/null
    wait $NS_PID $SS_PID 2>/dev/null
    echo "✅ Servers stopped"
}

trap cleanup EXIT INT TERM

# Keep script running
echo "Servers are running. Press Ctrl+C to stop."
echo ""
echo "To test manually:"
echo "  ./bin/client"
echo ""
echo "Or run automated tests:"
echo "  bash tests/comprehensive_write_test.sh"
echo ""

# Wait indefinitely
wait
