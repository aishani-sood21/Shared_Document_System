#!/bin/bash

echo "═══════════════════════════════════════════════════════════"
echo "  🚀 Docs++ System Startup Helper"
echo "═══════════════════════════════════════════════════════════"
echo ""

# Check if executables exist
if [ ! -f "bin/nameserver" ] || [ ! -f "bin/storageserver" ] || [ ! -f "bin/client" ]; then
    echo "❌ Executables not found. Building project..."
    make clean && make
    if [ $? -ne 0 ]; then
        echo "❌ Build failed. Please fix compilation errors."
        exit 1
    fi
    echo "✅ Build successful!"
    echo ""
fi

# Kill existing servers
echo "🔍 Checking for existing servers..."
if pgrep -x "nameserver" > /dev/null || pgrep -x "storageserver" > /dev/null; then
    echo "⚠️  Found running servers. Stopping them..."
    killall nameserver storageserver 2>/dev/null
    sleep 1
    echo "✅ Stopped old servers"
else
    echo "✅ No existing servers found"
fi
echo ""

# Check if ports are free
echo "🔍 Checking ports..."
if lsof -Pi :8000 -sTCP:LISTEN -t >/dev/null 2>&1; then
    echo "❌ Port 8000 is in use!"
    echo "   Run: lsof -i :8000"
    exit 1
fi
if lsof -Pi :9000 -sTCP:LISTEN -t >/dev/null 2>&1; then
    echo "❌ Port 9000 is in use!"
    echo "   Run: lsof -i :9000"
    exit 1
fi
echo "✅ Ports 8000 and 9000 are available"
echo ""

echo "═══════════════════════════════════════════════════════════"
echo "  Starting Servers..."
echo "═══════════════════════════════════════════════════════════"
echo ""

# Start nameserver in background
echo "📡 Starting Name Server on port 8000..."
./bin/nameserver 8000 > /tmp/nameserver.out 2>&1 &
NS_PID=$!
echo "   PID: $NS_PID"

# Wait for nameserver to be ready
echo "   Waiting for nameserver to initialize..."
sleep 2

# Check if nameserver is running
if ! kill -0 $NS_PID 2>/dev/null; then
    echo "❌ Nameserver failed to start!"
    echo "   Check: cat /tmp/nameserver.out"
    exit 1
fi

# Check if nameserver is listening
if ! lsof -Pi :8000 -sTCP:LISTEN -t >/dev/null 2>&1; then
    echo "❌ Nameserver not listening on port 8000!"
    echo "   Check: cat /tmp/nameserver.out"
    kill $NS_PID 2>/dev/null
    exit 1
fi
echo "✅ Name Server running (PID: $NS_PID)"
echo ""

# Start storage server in background
echo "💾 Starting Storage Server on port 9000..."
./bin/storageserver store1 0.0.0.0 9000 127.0.0.1 8000 > /tmp/storageserver.out 2>&1 &
SS_PID=$!
echo "   PID: $SS_PID"

# Wait for storage server to register
echo "   Waiting for registration..."
sleep 2

# Check if storage server is running
if ! kill -0 $SS_PID 2>/dev/null; then
    echo "❌ Storage server failed to start!"
    echo "   Check: cat /tmp/storageserver.out"
    echo "   Stopping nameserver..."
    kill $NS_PID 2>/dev/null
    exit 1
fi

# Check if storage server registered
if grep -q "Registered storage: store1" /tmp/storageserver.out 2>/dev/null || \
   grep -q "Storage server registered: store1" nameserver.log 2>/dev/null; then
    echo "✅ Storage Server running and registered (PID: $SS_PID)"
else
    echo "⚠️  Storage Server running but registration unclear"
    echo "   Check: cat /tmp/storageserver.out"
    echo "   Check: tail nameserver.log"
fi
echo ""

echo "═══════════════════════════════════════════════════════════"
echo "  ✅ System is Ready!"
echo "═══════════════════════════════════════════════════════════"
echo ""
echo "📊 Server Status:"
echo "   Name Server:    PID $NS_PID on port 8000"
echo "   Storage Server: PID $SS_PID on port 9000"
echo ""
echo "📝 Logs:"
echo "   nameserver.log"
echo "   storageserver.log"
echo "   /tmp/nameserver.out (stdout)"
echo "   /tmp/storageserver.out (stdout)"
echo ""
echo "═══════════════════════════════════════════════════════════"
echo "  🎯 Test Commands"
echo "═══════════════════════════════════════════════════════════"
echo ""
echo "Interactive client:"
echo "  ./bin/client alice"
echo ""
echo "Example operations:"
echo "  > CREATE test.txt"
echo "  > WRITE test.txt 0"
echo "  > READ test.txt"
echo "  > VIEW -al"
echo "  > QUIT"
echo ""
echo "Quick test:"
echo "  ./bin/client alice <<EOF"
echo "  CREATE demo.txt"
echo "  QUIT"
echo "  EOF"
echo ""
echo "═══════════════════════════════════════════════════════════"
echo "  🛑 Stop Servers"
echo "═══════════════════════════════════════════════════════════"
echo ""
echo "Kill by PID:"
echo "  kill $NS_PID $SS_PID"
echo ""
echo "Kill all:"
echo "  killall nameserver storageserver"
echo ""
echo "Or run:"
echo "  ./stop_servers.sh"
echo ""
echo "═══════════════════════════════════════════════════════════"
echo ""
echo "Press Ctrl+C to stop both servers, or close this terminal."
echo ""

# Create stop script
cat > stop_servers.sh <<'STOP_SCRIPT'
#!/bin/bash
echo "🛑 Stopping Docs++ servers..."
killall nameserver storageserver 2>/dev/null
sleep 1
if pgrep -x "nameserver" > /dev/null || pgrep -x "storageserver" > /dev/null; then
    echo "⚠️  Some processes still running, force killing..."
    killall -9 nameserver storageserver 2>/dev/null
fi
echo "✅ All servers stopped"
STOP_SCRIPT
chmod +x stop_servers.sh

# Keep script running and forward signals
trap "echo ''; echo '🛑 Shutting down servers...'; kill $NS_PID $SS_PID 2>/dev/null; exit 0" INT TERM

# Monitor servers
while true; do
    if ! kill -0 $NS_PID 2>/dev/null; then
        echo "❌ Name Server (PID $NS_PID) has stopped!"
        kill $SS_PID 2>/dev/null
        exit 1
    fi
    if ! kill -0 $SS_PID 2>/dev/null; then
        echo "❌ Storage Server (PID $SS_PID) has stopped!"
        kill $NS_PID 2>/dev/null
        exit 1
    fi
    sleep 5
done
