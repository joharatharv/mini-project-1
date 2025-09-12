#!/bin/bash

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Configuration
SERVER_PORT=8080
TEST_PORT=9090
SERVER_IP="127.0.0.1"
LOSS_RATE=0.1
HIGH_LOSS_RATE=0.3

# Test files
SMALL_FILE="small_test.txt"
MEDIUM_FILE="medium_test.txt"
LARGE_FILE="large_test.txt"
OUTPUT_FILE="output_test.txt"

# Create test files
create_test_files() {
    echo -e "${BLUE}Creating test files...${NC}"
    
    # Small file
    echo "This is a small test file for SHAM protocol verification" > $SMALL_FILE
    echo "Line 2 of the test file" >> $SMALL_FILE
    echo "Line 3 with special characters: !@#$%^&*()" >> $SMALL_FILE
    
    # Medium file (~5KB)
    base64 /dev/urandom | head -c 5120 > $MEDIUM_FILE
    
    # Large file (~50KB)
    base64 /dev/urandom | head -c 51200 > $LARGE_FILE
    
    echo -e "${GREEN}Test files created:${NC}"
    ls -la $SMALL_FILE $MEDIUM_FILE $LARGE_FILE
    echo
}

# Cleanup function
cleanup() {
    echo -e "${BLUE}Cleaning up...${NC}"
    pkill -f "./server" 2>/dev/null
    pkill -f "./client" 2>/dev/null
    rm -f $SMALL_FILE $MEDIUM_FILE $LARGE_FILE output_*.txt server_log.txt client_log.txt server_output.txt client_output.txt
    unset RUDP_LOG
    echo -e "${GREEN}Cleanup completed${NC}"
    echo
}

# Error handler
error_exit() {
    echo -e "${RED}ERROR: $1${NC}"
    cleanup
    exit 1
}

# Verify files are identical
verify_files() {
    local input_file=$1
    local output_file=$2
    local test_name=$3
    
    if cmp -s "$input_file" "$output_file"; then
        echo -e "${GREEN}✓ $test_name: Files are identical${NC}"
        return 0
    else
        echo -e "${RED}✗ $test_name: Files differ!${NC}"
        echo "Input MD5:  $(md5sum "$input_file" | cut -d' ' -f1)"
        echo "Output MD5: $(md5sum "$output_file" | cut -d' ' -f1)"
        return 1
    fi
}

# Check logs for patterns
check_logs() {
    local pattern=$1
    local expected_count=$2
    local test_name=$3
    local log_file=$4
    
    local count=$(grep -c "$pattern" "$log_file" 2>/dev/null || echo 0)
    
    if [ "$expected_count" = "any" ]; then
        if [ $count -gt 0 ]; then
            echo -e "${GREEN}✓ $test_name: Found $count occurrences of '$pattern'${NC}"
            return 0
        else
            echo -e "${RED}✗ $test_name: No occurrences of '$pattern' found${NC}"
            return 1
        fi
    else
        if [ $count -eq $expected_count ]; then
            echo -e "${GREEN}✓ $test_name: Found exactly $count occurrences of '$pattern'${NC}"
            return 0
        else
            echo -e "${YELLOW}? $test_name: Found $count occurrences of '$pattern' (expected $expected_count)${NC}"
            return 2
        fi
    fi
}

# Wait for process to complete
wait_for_process() {
    local pid=$1
    local timeout=$2
    local count=0
    
    while kill -0 $pid 2>/dev/null && [ $count -lt $timeout ]; do
        sleep 1
        count=$((count + 1))
    done
    
    if kill -0 $pid 2>/dev/null; then
        kill -9 $pid 2>/dev/null
        echo -e "${YELLOW}Process timed out, killed${NC}"
        return 1
    fi
    return 0
}

# Test 1: Basic File Transfer without Packet Loss
test_basic_transfer() {
    echo -e "${BLUE}=== Test 1: Basic File Transfer without Packet Loss ===${NC}"
    
    export RUDP_LOG=1
    ./server $SERVER_PORT > server_output.txt 2>&1 &
    SERVER_PID=$!
    
    sleep 2 # Give server time to start
    
    ./client $SERVER_IP $SERVER_PORT $SMALL_FILE output_1.txt > client_output.txt 2>&1 &
    CLIENT_PID=$!
    
    wait_for_process $CLIENT_PID 30
    
    kill $SERVER_PID 2>/dev/null
    
    verify_files $SMALL_FILE output_1.txt "Basic transfer"
    check_logs "RETX" 0 "No retransmissions" client_log.txt
    check_logs "DROP" 0 "No packet drops" client_log.txt
    
    echo
}

# Test 2: File Transfer with Packet Loss
test_packet_loss() {
    echo -e "${BLUE}=== Test 2: File Transfer with Packet Loss ($LOSS_RATE) ===${NC}"
    
    export RUDP_LOG=1
    ./server $SERVER_PORT $LOSS_RATE > server_output.txt 2>&1 &
    SERVER_PID=$!
    
    sleep 2
    
    ./client $SERVER_IP $SERVER_PORT $MEDIUM_FILE output_2.txt $LOSS_RATE > client_output.txt 2>&1 &
    CLIENT_PID=$!
    
    wait_for_process $CLIENT_PID 60
    
    kill $SERVER_PID 2>/dev/null
    
    verify_files $MEDIUM_FILE output_2.txt "Packet loss transfer"
    check_logs "RETX" "any" "Retransmissions occurred" client_log.txt
    check_logs "DROP" "any" "Packet drops occurred" client_log.txt
    
    echo
}

# Test 3: High Packet Loss Rate
test_high_packet_loss() {
    echo -e "${BLUE}=== Test 3: High Packet Loss Rate ($HIGH_LOSS_RATE) ===${NC}"
    
    export RUDP_LOG=1
    ./server $SERVER_PORT $HIGH_LOSS_RATE > server_output.txt 2>&1 &
    SERVER_PID=$!
    
    sleep 2
    
    ./client $SERVER_IP $SERVER_PORT $SMALL_FILE output_3.txt $HIGH_LOSS_RATE > client_output.txt 2>&1 &
    CLIENT_PID=$!
    
    wait_for_process $CLIENT_PID 60
    
    kill $SERVER_PID 2>/dev/null
    
    verify_files $SMALL_FILE output_3.txt "High loss transfer"
    
    local retx_count=$(grep -c "RETX" client_log.txt 2>/dev/null || echo 0)
    local drop_count=$(grep -c "DROP" client_log.txt 2>/dev/null || echo 0)
    
    echo -e "${YELLOW}Retransmissions: $retx_count, Drops: $drop_count${NC}"
    
    echo
}

# Test 4: Different File Sizes
test_different_sizes() {
    echo -e "${BLUE}=== Test 4: Different File Sizes ===${NC}"
    
    # Test small file
    export RUDP_LOG=1
    ./server $SERVER_PORT > server_output.txt 2>&1 &
    SERVER_PID=$!
    
    sleep 2
    
    ./client $SERVER_IP $SERVER_PORT $SMALL_FILE output_small.txt > client_output.txt 2>&1 &
    CLIENT_PID=$!
    
    wait_for_process $CLIENT_PID 30
    kill $SERVER_PID 2>/dev/null
    verify_files $SMALL_FILE output_small.txt "Small file transfer"
    
    # Test medium file
    export RUDP_LOG=1
    ./server $SERVER_PORT > server_output.txt 2>&1 &
    SERVER_PID=$!
    
    sleep 2
    
    ./client $SERVER_IP $SERVER_PORT $MEDIUM_FILE output_medium.txt > client_output.txt 2>&1 &
    CLIENT_PID=$!
    
    wait_for_process $CLIENT_PID 45
    kill $SERVER_PID 2>/dev/null
    verify_files $MEDIUM_FILE output_medium.txt "Medium file transfer"
    
    # Test large file
    export RUDP_LOG=1
    ./server $SERVER_PORT > server_output.txt 2>&1 &
    SERVER_PID=$!
    
    sleep 2
    
    ./client $SERVER_IP $SERVER_PORT $LARGE_FILE output_large.txt > client_output.txt 2>&1 &
    CLIENT_PID=$!
    
    wait_for_process $CLIENT_PID 120
    kill $SERVER_PID 2>/dev/null
    verify_files $LARGE_FILE output_large.txt "Large file transfer"
    
    echo
}

# Test 5: Different Port
test_different_port() {
    echo -e "${BLUE}=== Test 5: Different Port ($TEST_PORT) ===${NC}"
    
    export RUDP_LOG=1
    ./server $TEST_PORT > server_output.txt 2>&1 &
    SERVER_PID=$!
    
    sleep 2
    
    ./client $SERVER_IP $TEST_PORT $SMALL_FILE output_port.txt > client_output.txt 2>&1 &
    CLIENT_PID=$!
    
    wait_for_process $CLIENT_PID 30
    
    kill $SERVER_PID 2>/dev/null
    
    verify_files $SMALL_FILE output_port.txt "Different port transfer"
    
    echo
}

# Test 6: Without Logging
test_without_logging() {
    echo -e "${BLUE}=== Test 6: Without Logging ===${NC}"
    
    unset RUDP_LOG
    rm -f server_log.txt client_log.txt 2>/dev/null
    
    ./server $SERVER_PORT > server_output.txt 2>&1 &
    SERVER_PID=$!
    
    sleep 2
    
    ./client $SERVER_IP $SERVER_PORT $SMALL_FILE output_nolog.txt > client_output.txt 2>&1 &
    CLIENT_PID=$!
    
    wait_for_process $CLIENT_PID 30
    
    kill $SERVER_PID 2>/dev/null
    
    verify_files $SMALL_FILE output_nolog.txt "No logging transfer"
    
    # Check that no log files were created
    if [ ! -f "server_log.txt" ] && [ ! -f "client_log.txt" ]; then
        echo -e "${GREEN}✓ No log files created when logging disabled${NC}"
    else
        echo -e "${RED}✗ Log files were created despite logging being disabled${NC}"
        ls -la server_log.txt client_log.txt 2>/dev/null || true
    fi
    
    echo
}

# Test 8: Chat Mode (basic test)
test_chat_mode() {
    echo -e "${BLUE}=== Test 8: Chat Mode (Basic Test) ===${NC}"
    
    echo -e "${YELLOW}This test requires manual verification${NC}"
    echo "Start server:    ./server $SERVER_PORT --chat"
    echo "Start client:    ./client $SERVER_IP $SERVER_PORT --chat"
    echo "Test by typing messages in both windows"
    echo "Type '/quit' to test connection termination"
    echo
    
    read -p "Press Enter when you've completed the chat mode test..."
    echo -e "${GREEN}Chat mode test completed${NC}"
    echo
}

# Main execution
main() {
    echo -e "${BLUE}=== SHAM Protocol Comprehensive Verification ===${NC}"
    echo
    
    # Check if executables exist
    if [ ! -f "./server" ] || [ ! -f "./client" ]; then
        error_exit "Server or client executable not found. Please compile first with 'make'"
    fi
    
    create_test_files
    
    # Run tests
    test_basic_transfer
    test_packet_loss
    test_high_packet_loss
    test_different_sizes
    test_different_port
    test_without_logging
    test_chat_mode
    
    echo -e "${BLUE}=== Verification Complete ===${NC}"
    echo -e "${GREEN}All tests completed. Check above for any failures.${NC}"
    
    cleanup
}

# Run main function
main "$@"