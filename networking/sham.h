#ifndef SHAM_H
#define SHAM_H

#include <stdint.h>
#include <stddef.h>
#include <sys/time.h>

// S.H.A.M. Header Structure
struct sham_header {
    uint32_t seq_num;        // Sequence Number
    uint32_t ack_num;        // Acknowledgment Number
    uint16_t flags;          // Control flags (SYN, ACK, FIN)
    uint16_t window_size;    // Flow control window size
};

// Flag definitions
#define SYN_FLAG 0x1
#define ACK_FLAG 0x2
#define FIN_FLAG 0x4

// Protocol constants
#define MAX_PAYLOAD_SIZE 1024
#define WINDOW_SIZE 10
#define DEFAULT_TIMEOUT 500000  // 500ms in microseconds
#define MAX_RETRIES 5

// Packet structure with header and payload
struct sham_packet {
    struct sham_header header;
    char payload[MAX_PAYLOAD_SIZE];
    size_t payload_len;
};

// Function declarations
void log_event(const char* message, uint32_t seq_num, uint32_t ack_num, uint16_t window_size, size_t len);
uint16_t parse_flags(uint16_t flags);
char* flags_to_str(uint16_t flags);

#endif // SHAM_H