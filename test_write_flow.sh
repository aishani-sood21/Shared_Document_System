#!/bin/bash

# Test the new WRITE flow

echo "Testing WRITE command flow..."
echo ""
echo "Expected interaction:"
echo "> WRITE mouse.txt 0"
echo "Client: 0 Im"
echo "Client: 1 just"
echo "Client: 2 a"
echo "Client: 3 mouse."
echo "Client: ETIRW"
echo "Write Successful!"
echo "> "
echo ""
echo "Starting interactive test..."
echo "Press Ctrl+C to exit after testing"
echo ""

./bin/client alice
