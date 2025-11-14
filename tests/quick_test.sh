#!/bin/bash
# Quick validation test for bonus features

echo "Quick Bonus Features Test"
echo "=========================="

# Start servers
./bin/nameserver 8000 &
NS_PID=$!
sleep 1
./bin/storageserver 127.0.0.1 8000 9001 &
SS1_PID=$!
sleep 1
./bin/storageserver 127.0.0.1 8000 9002 &
SS2_PID=$!
sleep 2

echo "Testing folders..."
echo -e "CREATEFOLDER /test\nCREATE f.txt\nMOVE f.txt /test\nVIEWFOLDER /test\nexit" | timeout 5 ./bin/client alice | grep -q "moved" && echo "✓ Folders work" || echo "✗ Folders failed"

echo "Testing checkpoints..."
echo -e "CREATE c.txt\nWRITE c.txt 0\nv1\n.\nCHECKPOINT c.txt cp1\nLISTCHECKPOINTS c.txt\nexit" | timeout 5 ./bin/client alice | grep -q "cp1" && echo "✓ Checkpoints work" || echo "✗ Checkpoints failed"

echo "Testing access requests..."
echo -e "CREATE p.txt\nexit" | timeout 5 ./bin/client alice > /dev/null
echo -e "REQUESTACCESS p.txt read\nexit" | timeout 5 ./bin/client bob | grep -q "submitted" && echo "✓ Access requests work" || echo "✗ Access requests failed"

echo "Testing replication..."
grep -q "replicated to storage" nameserver.log && echo "✓ Replication enabled" || echo "⚠ Check if multiple storage servers needed"

# Cleanup
kill $NS_PID $SS1_PID $SS2_PID 2>/dev/null
wait 2>/dev/null

echo ""
echo "Quick test complete. Run ./test_complete_system.sh for full tests."
echo "Or follow MANUAL_TESTING_COMPLETE.txt for step-by-step manual testing."
