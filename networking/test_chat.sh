#!/bin/bash

# Test script for bidirectional chat
echo "Testing bidirectional chat functionality"

# Clean up any previous log files
rm -f client_log.txt server_log.txt

# Set up logging
export RUDP_LOG=1

echo "Starting server in background..."
timeout 30 ./server 8080 --chat &
SERVER_PID=$!

sleep 2

echo "Starting client..."
echo "You can now test the bidirectional chat!"
echo "Type messages and they should appear on both sides."
echo "Type /quit to end the session."

./client 127.0.0.1 8080 --chat

# Clean up
kill $SERVER_PID 2>/dev/null
wait $SERVER_PID 2>/dev/null

echo "Chat test completed. Check the log files for details:"
echo "- client_log.txt"  
echo "- server_log.txt"
