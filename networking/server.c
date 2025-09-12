#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/time.h>
#include <time.h>
#include <fcntl.h>
#include <errno.h>
#include <openssl/md5.h>
#include "sham.h"

#define MAX_BUFFER_SIZE 65536
#define RECV_WINDOW_SIZE 8192

#define DEBUG_SEQUENCE 1

// Global variables
FILE *log_file = NULL;
int loss_rate = 0;                           // 0-100 scale
char output_filename[256] = "received_file"; // Default output filename

// Function prototypes
void setup_server_socket(int *sockfd, int port);
void perform_three_way_handshake(int sockfd, struct sockaddr_in *client_addr, socklen_t *addr_len,
                                 uint32_t *initial_seq, uint32_t *initial_ack);
void handle_file_transfer(int sockfd, struct sockaddr_in client_addr, socklen_t addr_len,
                          uint32_t initial_seq, uint32_t initial_ack);
void handle_chat_mode(int sockfd, struct sockaddr_in client_addr, socklen_t addr_len,
                      uint32_t initial_seq, uint32_t initial_ack);
void perform_four_way_handshake(int sockfd, struct sockaddr_in client_addr, socklen_t addr_len,
                                uint32_t *seq_num, uint32_t *ack_num);
int should_drop_packet();
void calculate_md5(char *filename, char *md5_hash);
void receive_filename(int sockfd, struct sockaddr_in client_addr, socklen_t addr_len);

// Logging function
void log_event(const char *message, uint32_t seq_num, uint32_t ack_num, uint16_t window_size, size_t len)
{
    if (log_file == NULL)
        return;

    char time_buffer[30];
    struct timeval tv;
    time_t curtime;

    gettimeofday(&tv, NULL);
    curtime = tv.tv_sec;

    strftime(time_buffer, 30, "%Y-%m-%d %H:%M:%S", localtime(&curtime));
    fprintf(log_file, "[%s.%06ld] [LOG] %s", time_buffer, tv.tv_usec, message);

    if (seq_num != 0)
        fprintf(log_file, " SEQ=%u", seq_num);
    if (ack_num != 0)
        fprintf(log_file, " ACK=%u", ack_num);
    if (window_size != 0)
        fprintf(log_file, " WIN=%u", window_size);
    if (len != 0)
        fprintf(log_file, " LEN=%zu", len);
    fprintf(log_file, "\n");
    fflush(log_file);
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        fprintf(stderr, "Usage: %s <port> [--chat] [loss_rate]\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    int port = atoi(argv[1]);
    int chat_mode = 0;
    loss_rate = 0;

    // Parse command line arguments
    for (int i = 2; i < argc; i++)
    {
        if (strcmp(argv[i], "--chat") == 0)
        {
            chat_mode = 1;
        }
        else
        {
            loss_rate = (int)(atof(argv[i]) * 100);
        }
    }

    // Setup logging if environment variable is set
    if (getenv("RUDP_LOG") != NULL && strcmp(getenv("RUDP_LOG"), "1") == 0)
    {
        log_file = fopen("server_log.txt", "w");
        if (log_file == NULL)
        {
            perror("Failed to open log file");
        }
    }

    int sockfd;
    struct sockaddr_in client_addr;
    socklen_t addr_len = sizeof(client_addr);

    setup_server_socket(&sockfd, port);

    printf("Server listening on port %d\n", port);
    printf("Chat mode: %s\n", chat_mode ? "enabled" : "disabled");
    printf("Packet loss rate: %d%%\n", loss_rate);

    // Wait for client connection
    uint32_t initial_seq = 0, initial_ack = 0;
    perform_three_way_handshake(sockfd, &client_addr, &addr_len, &initial_seq, &initial_ack);

    if (chat_mode)
    {
        handle_chat_mode(sockfd, client_addr, addr_len, initial_seq, initial_ack);
    }
    else
    {
        // Receive the output filename from client first
        receive_filename(sockfd, client_addr, addr_len);
        handle_file_transfer(sockfd, client_addr, addr_len, initial_seq, initial_ack);
    }

    close(sockfd);
    if (log_file != NULL)
        fclose(log_file);

    return 0;
}

void setup_server_socket(int *sockfd, int port)
{
    *sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (*sockfd < 0)
    {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(port);

    if (bind(*sockfd, (const struct sockaddr *)&server_addr, sizeof(server_addr)) < 0)
    {
        perror("Bind failed");
        exit(EXIT_FAILURE);
    }
}

void receive_filename(int sockfd, struct sockaddr_in client_addr, socklen_t addr_len)
{
    struct sham_packet packet;
    socklen_t len = addr_len;

    // Receive filename packet
    int n = recvfrom(sockfd, &packet, sizeof(packet), 0, (struct sockaddr *)&client_addr, &len);

    if (n < 0)
    {
        perror("recvfrom failed");
        return;
    }

    // Extract filename from payload
    if (packet.payload_len > 0 && packet.payload_len < sizeof(output_filename))
    {
        strncpy(output_filename, packet.payload, packet.payload_len);
        output_filename[packet.payload_len] = '\0';
        printf("Will save file as: %s\n", output_filename);

        // Send ACK for filename
        struct sham_packet ack_packet;
        memset(&ack_packet, 0, sizeof(ack_packet));
        ack_packet.header.seq_num = 0;
        ack_packet.header.ack_num = packet.header.seq_num + packet.payload_len;
        ack_packet.header.flags = ACK_FLAG;
        ack_packet.header.window_size = RECV_WINDOW_SIZE;

        sendto(sockfd, &ack_packet, sizeof(ack_packet), 0,
               (struct sockaddr *)&client_addr, addr_len);
    }
}

void perform_three_way_handshake(int sockfd, struct sockaddr_in *client_addr, socklen_t *addr_len,
                                 uint32_t *initial_seq, uint32_t *initial_ack)
{
    struct sham_packet packet;

    // Step 1: Receive SYN
    recvfrom(sockfd, &packet, sizeof(packet), 0, (struct sockaddr *)client_addr, addr_len);

    if (!(packet.header.flags & SYN_FLAG))
    {
        fprintf(stderr, "Expected SYN packet\n");
        exit(EXIT_FAILURE);
    }

    *initial_ack = packet.header.seq_num + 1;
    log_event("RCV SYN", packet.header.seq_num, 0, 0, 0);

    // Step 2: Send SYN-ACK
    *initial_seq = 5000; // Server's initial sequence number

    struct sham_packet syn_ack_packet;
    memset(&syn_ack_packet, 0, sizeof(syn_ack_packet));
    syn_ack_packet.header.seq_num = *initial_seq;
    syn_ack_packet.header.ack_num = *initial_ack;
    syn_ack_packet.header.flags = SYN_FLAG | ACK_FLAG;
    syn_ack_packet.header.window_size = RECV_WINDOW_SIZE;

    sendto(sockfd, &syn_ack_packet, sizeof(syn_ack_packet), 0,
           (struct sockaddr *)client_addr, *addr_len);

    log_event("SND SYN-ACK", syn_ack_packet.header.seq_num, syn_ack_packet.header.ack_num, 0, 0);

    // Step 3: Receive ACK
    recvfrom(sockfd, &packet, sizeof(packet), 0, (struct sockaddr *)client_addr, addr_len);

    if (!(packet.header.flags & ACK_FLAG) || packet.header.ack_num != *initial_seq + 1)
    {
        fprintf(stderr, "Invalid ACK packet\n");
        exit(EXIT_FAILURE);
    }

    log_event("RCV ACK FOR SYN", 0, 0, 0, 0);
    printf("Connection established\n");
}

void handle_file_transfer(int sockfd, struct sockaddr_in client_addr, socklen_t addr_len,
                          uint32_t initial_seq, uint32_t initial_ack)
{
    FILE *file = fopen(output_filename, "wb");
    if (file == NULL)
    {
        perror("Failed to open output file");
        return;
    }

    uint32_t expected_seq = initial_ack + strlen(output_filename);
    char buffer[MAX_BUFFER_SIZE];
    uint32_t last_ack_sent = initial_ack - 1;
    uint16_t current_window = RECV_WINDOW_SIZE;

#ifdef DEBUG_SEQUENCE
    printf("DEBUG: Expected sequence number start: %u\n", expected_seq);
#endif

    while (1)
    {
        struct sham_packet packet;
        socklen_t len = addr_len;
        int n = recvfrom(sockfd, &packet, sizeof(packet), 0, (struct sockaddr *)&client_addr, &len);

#ifdef DEBUG_SEQUENCE
        printf("DEBUG: Received packet seq=%u, len=%zu, expected_seq=%u\n",
               packet.header.seq_num, packet.payload_len, expected_seq);
#endif
        if (n < 0)
        {
            perror("recvfrom failed");
            continue;
        }

        // Check if it's a FIN packet
        if (packet.header.flags & FIN_FLAG)
        {
            log_event("RCV FIN", packet.header.seq_num, 0, 0, 0);
            perform_four_way_handshake(sockfd, client_addr, addr_len, &initial_seq, &expected_seq);
            break;
        }

        // Simulate packet loss
        if (should_drop_packet())
        {
            log_event("DROP DATA", packet.header.seq_num, 0, 0, packet.payload_len);
            continue;
        }

        log_event("RCV DATA", packet.header.seq_num, 0, 0, packet.payload_len);

        // Check if this is the expected packet
        if (packet.header.seq_num == expected_seq)
        {
            // Write data to file
            fwrite(packet.payload, 1, packet.payload_len, file);
            expected_seq += packet.payload_len;
            last_ack_sent = expected_seq;

            // Send ACK
            struct sham_packet ack_packet;
            memset(&ack_packet, 0, sizeof(ack_packet));
            ack_packet.header.seq_num = initial_seq;
            ack_packet.header.ack_num = expected_seq;
            ack_packet.header.flags = ACK_FLAG;
            ack_packet.header.window_size = current_window;

            sendto(sockfd, &ack_packet, sizeof(ack_packet), 0,
                   (struct sockaddr *)&client_addr, addr_len);

            log_event("SND ACK", 0, ack_packet.header.ack_num, ack_packet.header.window_size, 0);
        }
        else if (packet.header.seq_num > expected_seq)
        {
            // Out-of-order packet, buffer it (not implemented in this simplified version)
            // Still send ACK for the last in-order byte
            struct sham_packet ack_packet;
            memset(&ack_packet, 0, sizeof(ack_packet));
            ack_packet.header.seq_num = initial_seq;
            ack_packet.header.ack_num = expected_seq;
            ack_packet.header.flags = ACK_FLAG;
            ack_packet.header.window_size = current_window;

            sendto(sockfd, &ack_packet, sizeof(ack_packet), 0,
                   (struct sockaddr *)&client_addr, addr_len);

            log_event("SND ACK", 0, ack_packet.header.ack_num, ack_packet.header.window_size, 0);
        }
        // Else, it's a duplicate packet, just ignore
    }

    fclose(file);

    // Calculate and print MD5
    char md5_hash[33];
    calculate_md5(output_filename, md5_hash);
    printf("MD5: %s\n", md5_hash);
}

// Other functions remain the same as before...
// handle_chat_mode, perform_four_way_handshake, should_drop_packet, calculate_md5

void handle_chat_mode(int sockfd, struct sockaddr_in client_addr, socklen_t addr_len,
                      uint32_t initial_seq, uint32_t initial_ack)
{
    fd_set read_fds;
    char buffer[MAX_PAYLOAD_SIZE];
    uint32_t seq_num = initial_seq + 1;  // Server's next sequence number after SYN-ACK
    uint32_t ack_num = initial_ack;
    uint16_t current_window = RECV_WINDOW_SIZE;

    printf("Chat mode started. Type /quit to end the chat.\n");

    while (1)
    {
        FD_ZERO(&read_fds);
        FD_SET(0, &read_fds); // stdin
        FD_SET(sockfd, &read_fds);

        int max_fd = (sockfd > 0) ? sockfd : 0;

        if (select(max_fd + 1, &read_fds, NULL, NULL, NULL) < 0)
        {
            perror("select failed");
            break;
        }

        // Check for user input
        if (FD_ISSET(0, &read_fds))
        {
            if (fgets(buffer, MAX_PAYLOAD_SIZE, stdin) == NULL)
            {
                break;
            }

            // Check for quit command
            if (strncmp(buffer, "/quit", 5) == 0)
            {
                perform_four_way_handshake(sockfd, client_addr, addr_len, &seq_num, &ack_num);
                break;
            }

            // Send message
            struct sham_packet packet;
            memset(&packet, 0, sizeof(packet));
            packet.header.seq_num = seq_num;
            packet.header.ack_num = ack_num;
            packet.header.flags = 0;
            packet.header.window_size = current_window;

            size_t msg_len = strlen(buffer);
            memcpy(packet.payload, buffer, msg_len);
            packet.payload_len = msg_len;

            sendto(sockfd, &packet, sizeof(packet), 0,
                   (struct sockaddr *)&client_addr, addr_len);

            log_event("SND DATA", packet.header.seq_num, 0, 0, packet.payload_len);
            seq_num += msg_len;
        }

        // Check for incoming data
        if (FD_ISSET(sockfd, &read_fds))
        {
            struct sham_packet packet;
            socklen_t len = addr_len;
            int n = recvfrom(sockfd, &packet, sizeof(packet), 0, (struct sockaddr *)&client_addr, &len);

            if (n < 0)
            {
                perror("recvfrom failed");
                continue;
            }

            // Check for FIN packet
            if (packet.header.flags & FIN_FLAG)
            {
                log_event("RCV FIN", packet.header.seq_num, 0, 0, 0);
                perform_four_way_handshake(sockfd, client_addr, addr_len, &seq_num, &ack_num);
                break;
            }

            // Simulate packet loss
            if (should_drop_packet())
            {
                log_event("DROP DATA", packet.header.seq_num, 0, 0, packet.payload_len);
                continue;
            }

            log_event("RCV DATA", packet.header.seq_num, 0, 0, packet.payload_len);

            // Process message - check sequence number match
            if (packet.header.seq_num == ack_num)
            {
                // Only process messages with actual content
                if (packet.payload_len > 0 && packet.payload_len < MAX_PAYLOAD_SIZE)
                {
                    // Ensure null termination
                    packet.payload[packet.payload_len] = '\0';
                    printf("Peer: %s", packet.payload);        
                    fflush(stdout);  
                }
                
                // Update expected sequence number
                ack_num += packet.payload_len;

                // Send ACK
                struct sham_packet ack_packet;
                memset(&ack_packet, 0, sizeof(ack_packet));
                ack_packet.header.seq_num = seq_num;
                ack_packet.header.ack_num = ack_num;
                ack_packet.header.flags = ACK_FLAG;
                ack_packet.header.window_size = current_window;

                sendto(sockfd, &ack_packet, sizeof(ack_packet), 0,
                       (struct sockaddr *)&client_addr, addr_len);

                log_event("SND ACK", 0, ack_packet.header.ack_num, ack_packet.header.window_size, 0);
            }
            else
            {
                // Out of order or duplicate packet - just send ACK for last in-order byte
                struct sham_packet ack_packet;
                memset(&ack_packet, 0, sizeof(ack_packet));
                ack_packet.header.seq_num = seq_num;
                ack_packet.header.ack_num = ack_num; // ACK for last in-order byte
                ack_packet.header.flags = ACK_FLAG;
                ack_packet.header.window_size = current_window;

                sendto(sockfd, &ack_packet, sizeof(ack_packet), 0,
                       (struct sockaddr *)&client_addr, addr_len);

                log_event("SND DUP ACK", 0, ack_packet.header.ack_num, ack_packet.header.window_size, 0);
            }
        }
    }
}

void perform_four_way_handshake(int sockfd, struct sockaddr_in client_addr, socklen_t addr_len,
                                uint32_t *seq_num, uint32_t *ack_num)
{
    // Step 1: We've received FIN, send ACK
    struct sham_packet ack_packet;
    memset(&ack_packet, 0, sizeof(ack_packet));
    ack_packet.header.seq_num = *seq_num;
    ack_packet.header.ack_num = *ack_num + 1; // ACK the FIN
    ack_packet.header.flags = ACK_FLAG;
    ack_packet.header.window_size = RECV_WINDOW_SIZE;

    sendto(sockfd, &ack_packet, sizeof(ack_packet), 0,
           (struct sockaddr *)&client_addr, addr_len);

    log_event("SND ACK FOR FIN", 0, ack_packet.header.ack_num, 0, 0);

    // Step 2: Send our own FIN
    struct sham_packet fin_packet;
    memset(&fin_packet, 0, sizeof(fin_packet));
    fin_packet.header.seq_num = *seq_num;
    fin_packet.header.ack_num = *ack_num;
    fin_packet.header.flags = FIN_FLAG;
    fin_packet.header.window_size = RECV_WINDOW_SIZE;

    sendto(sockfd, &fin_packet, sizeof(fin_packet), 0,
           (struct sockaddr *)&client_addr, addr_len);

    log_event("SND FIN", fin_packet.header.seq_num, 0, 0, 0);

    // Step 3: Wait for final ACK
    struct sham_packet packet;
    recvfrom(sockfd, &packet, sizeof(packet), 0, (struct sockaddr *)&client_addr, &addr_len);

    if (packet.header.flags & ACK_FLAG && packet.header.ack_num == *seq_num + 1)
    {
        log_event("RCV ACK", 0, packet.header.ack_num, 0, 0);
        printf("Connection closed gracefully\n");
    }
}

int should_drop_packet()
{
    if (loss_rate == 0)
        return 0;

    int should_drop = (rand() % 100) < loss_rate;

// DEBUG: Print packet drop decision
#ifdef DEBUG_PACKET_LOSS
    printf("DEBUG: Loss rate: %d%%, random: %d, should drop: %d\n",
           loss_rate, rand() % 100, should_drop);
#endif

    return should_drop;
}

void calculate_md5(char *filename, char *md5_hash)
{
    FILE *file = fopen(filename, "rb");
    if (!file)
    {
        strcpy(md5_hash, "Error: Could not open file");
        return;
    }

    MD5_CTX md5_context;
    MD5_Init(&md5_context);

    unsigned char buffer[1024];
    size_t bytes_read;
    while ((bytes_read = fread(buffer, 1, sizeof(buffer), file)) != 0)
    {
        MD5_Update(&md5_context, buffer, bytes_read);
    }

    unsigned char digest[16];
    MD5_Final(digest, &md5_context);

    for (int i = 0; i < 16; i++)
    {
        sprintf(&md5_hash[i * 2], "%02x", (unsigned int)digest[i]);
    }
    md5_hash[32] = '\0';

    fclose(file);
}