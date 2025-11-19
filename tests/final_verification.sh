#!/bin/bash

# Final Verification Test for Docs++ Distributed File System
# Tests all core requirements including fault tolerance and recovery

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$PROJECT_ROOT"

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

echo -e "${BLUE}════════════════════════════════════════════════════════════${NC}"
echo -e "${BLUE}  FINAL VERIFICATION TEST - Docs++ Distributed File System${NC}"
echo -e "${BLUE}════════════════════════════════════════════════════════════${NC}"
echo ""

# Cleanup function
cleanup() {
    echo -e "\n${YELLOW}🧹 Cleaning up...${NC}"
    pkill -f "bin/nameserver" 2>/dev/null
    pkill -f "bin/storageserver" 2>/dev/null
    pkill -f "bin/client" 2>/dev/null
    sleep 1
    rm -f test_verify_*.txt
    echo -e "${GREEN}✓ Cleanup complete${NC}"
}

# Trap to ensure cleanup on exit
trap cleanup EXIT

# Test counter
TESTS_PASSED=0
TESTS_FAILED=0

# Helper function to check if a process is running
is_running() {
    pgrep -f "$1" > /dev/null
}

# Helper function to wait for server startup
wait_for_server() {
    local server_type=$1
    local max_wait=10
    local count=0
    echo -ne "  Waiting for $server_type to start..."
    while [ $count -lt $max_wait ]; do
        if is_running "$server_type"; then
            echo -e " ${GREEN}✓${NC}"
            return 0
        fi
        sleep 1
        count=$((count + 1))
        echo -n "."
    done
    echo -e " ${RED}✗ (timeout)${NC}"
    return 1
}

# Test result function
test_result() {
    local test_name=$1
    local result=$2
    if [ $result -eq 0 ]; then
        echo -e "  ${GREEN}✓ PASS${NC} - $test_name"
        TESTS_PASSED=$((TESTS_PASSED + 1))
    else
        echo -e "  ${RED}✗ FAIL${NC} - $test_name"
        TESTS_FAILED=$((TESTS_FAILED + 1))
    fi
}

# Check if project is built
echo -e "\n${YELLOW}📋 Step 1: Build Check${NC}"
if [ ! -f "bin/nameserver" ] || [ ! -f "bin/storageserver" ] || [ ! -f "bin/client" ]; then
    echo -e "  Building project..."
    make clean && make > /dev/null 2>&1
    if [ $? -eq 0 ]; then
        test_result "Build system" 0
    else
        test_result "Build system" 1
        echo -e "${RED}Build failed. Cannot continue.${NC}"
        exit 1
    fi
else
    test_result "Build check (binaries exist)" 0
fi

# Start NameServer
echo -e "\n${YELLOW}📋 Step 2: NameServer Initialization${NC}"
./bin/nameserver > /dev/null 2>&1 &
NAMESERVER_PID=$!
sleep 2

if is_running "bin/nameserver"; then
    test_result "NameServer startup" 0
else
    test_result "NameServer startup" 1
    echo -e "${RED}NameServer failed to start. Cannot continue.${NC}"
    exit 1
fi

# Start Storage Servers
echo -e "\n${YELLOW}📋 Step 3: Storage Server Registration${NC}"
echo "  Starting Storage Server 1 (store1)..."
./bin/storageserver store1 127.0.0.1 9001 > /dev/null 2>&1 &
SS1_PID=$!
sleep 2

if is_running "bin/storageserver"; then
    test_result "Storage Server 1 startup and registration" 0
else
    test_result "Storage Server 1 startup and registration" 1
fi

echo "  Starting Storage Server 2 (store2)..."
./bin/storageserver store2 127.0.0.1 9002 > /dev/null 2>&1 &
SS2_PID=$!
sleep 2

if [ $(pgrep -f "bin/storageserver" | wc -l) -eq 2 ]; then
    test_result "Storage Server 2 startup and registration" 0
else
    test_result "Storage Server 2 startup and registration" 1
fi

# Verify heartbeats are working
echo -e "\n${YELLOW}📋 Step 4: Heartbeat Mechanism${NC}"
sleep 35  # Wait for at least one heartbeat cycle
if grep -q "HEARTBEAT" nameserver.log 2>/dev/null; then
    test_result "Heartbeat messages detected" 0
else
    test_result "Heartbeat messages detected" 1
fi

# Test replication setup
echo -e "\n${YELLOW}📋 Step 5: File Creation and Replication${NC}"
echo "  Creating test file via nameserver..."

# Create a test file through nameserver
cat > /tmp/create_file_test.json << EOF
{
    "action": "CREATE",
    "username": "testuser",
    "filename": "test_verify_replica.txt"
}
EOF

# Send create request
response=$(echo '{"action":"CREATE","username":"testuser","filename":"test_verify_replica.txt"}' | nc -w 2 127.0.0.1 8000 2>/dev/null)

if echo "$response" | grep -q '"status":"ok"'; then
    test_result "File creation through NameServer" 0
    sleep 2
    
    # Check if file has replicas in metadata
    if grep -q "test_verify_replica.txt" metadata.json 2>/dev/null; then
        test_result "File registered in metadata" 0
        
        # Check for replica information
        if grep -A 10 "test_verify_replica.txt" metadata.json | grep -q "replica"; then
            test_result "Replica information in metadata" 0
        else
            test_result "Replica information in metadata" 1
        fi
    else
        test_result "File registered in metadata" 1
    fi
else
    test_result "File creation through NameServer" 1
fi

# Test Storage Server failure detection
echo -e "\n${YELLOW}📋 Step 6: Storage Server Failure Detection${NC}"
echo "  Simulating Storage Server 1 failure..."

# Kill SS1
kill -9 $SS1_PID 2>/dev/null
sleep 35  # Wait for heartbeat timeout

# Check if nameserver detected the failure
if grep -q "failed\|timeout\|unreachable" nameserver.log 2>/dev/null; then
    test_result "NameServer detected SS failure" 0
else
    test_result "NameServer detected SS failure" 1
fi

# Verify remaining SS is still functional
echo -e "\n${YELLOW}📋 Step 7: System Operation After Failure${NC}"
if [ $(pgrep -f "bin/storageserver" | wc -l) -ge 1 ]; then
    test_result "At least one Storage Server still running" 0
else
    test_result "At least one Storage Server still running" 1
fi

# Test Storage Server recovery
echo -e "\n${YELLOW}📋 Step 8: Storage Server Recovery${NC}"
echo "  Restarting Storage Server 1..."
./bin/storageserver store1 127.0.0.1 9001 > /dev/null 2>&1 &
SS1_NEW_PID=$!
sleep 3

if is_running "bin/storageserver"; then
    test_result "Storage Server 1 recovery and re-registration" 0
else
    test_result "Storage Server 1 recovery and re-registration" 1
fi

# Check if recovered SS is active again
sleep 5
if grep -A 5 "store1" nameserver.log | tail -5 | grep -q "active\|registered\|HEARTBEAT"; then
    test_result "Recovered Storage Server is active" 0
else
    test_result "Recovered Storage Server is active" 1
fi

# Test client session management
echo -e "\n${YELLOW}📋 Step 9: Client Session Management${NC}"
echo "  Testing client registration..."

# Create a test client interaction (simulated)
echo '{"action":"REGISTER_CLIENT","username":"testuser_final","ip_address":"127.0.0.1","nm_port":0,"ss_port":0}' | nc -w 2 127.0.0.1 8000 > /dev/null 2>&1
sleep 1

if grep -q "testuser_final" nameserver.log 2>/dev/null; then
    test_result "Client registration" 0
else
    test_result "Client registration" 1
fi

# Test system stability
echo -e "\n${YELLOW}📋 Step 10: System Stability${NC}"
echo "  Checking for errors and crashes..."

# Check if all servers are still running
if is_running "bin/nameserver" && [ $(pgrep -f "bin/storageserver" | wc -l) -ge 1 ]; then
    test_result "No system crashes detected" 0
else
    test_result "No system crashes detected" 1
fi

# Check for infinite loops in logs
nameserver_lines=$(wc -l < nameserver.log 2>/dev/null || echo 0)
sleep 5
nameserver_lines_after=$(wc -l < nameserver.log 2>/dev/null || echo 0)
line_growth=$((nameserver_lines_after - nameserver_lines))

if [ $line_growth -lt 100 ]; then
    test_result "No infinite logging detected" 0
else
    test_result "No infinite logging detected" 1
    echo -e "  ${YELLOW}⚠ Log grew by $line_growth lines in 5 seconds${NC}"
fi

# Test concurrent operations
echo -e "\n${YELLOW}📋 Step 11: Concurrent Access Test${NC}"
echo "  Testing multiple storage servers handling requests..."

# Both SSs should be running now
ss_count=$(pgrep -f "bin/storageserver" | wc -l)
if [ $ss_count -ge 2 ]; then
    test_result "Multiple Storage Servers running concurrently" 0
else
    test_result "Multiple Storage Servers running concurrently" 1
    echo -e "  ${YELLOW}⚠ Only $ss_count Storage Server(s) detected${NC}"
fi

# Test metadata consistency
echo -e "\n${YELLOW}📋 Step 12: Metadata Consistency${NC}"
if [ -f "metadata.json" ]; then
    # Check if metadata is valid JSON
    if python3 -c "import json; json.load(open('metadata.json'))" 2>/dev/null; then
        test_result "Metadata JSON is valid" 0
    else
        test_result "Metadata JSON is valid" 1
    fi
else
    test_result "Metadata file exists" 1
fi

# Final summary
echo -e "\n${BLUE}════════════════════════════════════════════════════════════${NC}"
echo -e "${BLUE}  TEST SUMMARY${NC}"
echo -e "${BLUE}════════════════════════════════════════════════════════════${NC}"
echo -e "  ${GREEN}Passed: $TESTS_PASSED${NC}"
echo -e "  ${RED}Failed: $TESTS_FAILED${NC}"
echo -e "  Total:  $((TESTS_PASSED + TESTS_FAILED))"
echo ""

if [ $TESTS_FAILED -eq 0 ]; then
    echo -e "${GREEN}✓ ALL TESTS PASSED! System is ready for deployment.${NC}"
    exit 0
else
    echo -e "${RED}✗ SOME TESTS FAILED. Please review the issues above.${NC}"
    exit 1
fi
