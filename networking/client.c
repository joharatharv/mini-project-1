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
#define SEND_WINDOW_SIZE 10
#define RECV_WINDOW_SIZE 8192

#define DEBUG_SLIDING_WINDOW 1
#define DEBUG_SEQUENCE 1

// Global variables
FILE *log_file = NULL;
int loss_rate = 0; // 0-100 scale

// Function prototypes
void setup_client_socket(int *sockfd, char *server_ip, int port, struct sockaddr_in *serv_addr);
void perform_three_way_handshake(int sockfd, struct sockaddr_in serv_addr, socklen_t addr_len,
                                 uint32_t *initial_seq, uint32_t *initial_ack);
void send_output_filename(int sockfd, struct sockaddr_in serv_addr, socklen_t addr_len,
                          char *output_file, uint32_t seq_num);
void send_file(int sockfd, struct sockaddr_in serv_addr, socklen_t addr_len,
               uint32_t initial_seq, uint32_t initial_ack, char *input_file, char *output_file);
void handle_chat_mode(int sockfd, struct sockaddr_in serv_addr, socklen_t addr_len,
                      uint32_t initial_seq, uint32_t initial_ack);
void perform_four_way_handshake(int sockfd, struct sockaddr_in serv_addr, socklen_t addr_len,
                                uint32_t *seq_num, uint32_t *ack_num);
int should_drop_packet();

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
    if (argc < 4)
    {
        fprintf(stderr, "Usage: %s <server_ip> <server_port> <input_file> <output_file_name> [loss_rate]\n", argv[0]);
        fprintf(stderr, "Or: %s <server_ip> <server_port> --chat [loss_rate]\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    char *server_ip = argv[1];
    int port = atoi(argv[2]);
    int chat_mode = 0;
    char *input_file = NULL;
    char *output_file = NULL;
    loss_rate = 0;

    // Parse command line arguments
    if (strcmp(argv[3], "--chat") == 0)
    {
        chat_mode = 1;
        if (argc > 4)
        {
            loss_rate = (int)(atof(argv[4]) * 100);
        }
    }
    else
    {
        input_file = argv[3];
        output_file = (argc > 4) ? argv[4] : "received_file";
        if (argc > 5)
        {
            loss_rate = (int)(atof(argv[5]) * 100);
        }
    }

    // Setup logging if environment variable is set
    if (getenv("RUDP_LOG") != NULL && strcmp(getenv("RUDP_LOG"), "1") == 0)
    {
        log_file = fopen("client_log.txt", "w");
        if (log_file == NULL)
        {
            perror("Failed to open log file");
        }
    }

    int sockfd;
    struct sockaddr_in serv_addr;
    socklen_t addr_len = sizeof(serv_addr);

    setup_client_socket(&sockfd, server_ip, port, &serv_addr);

    printf("Connecting to server %s:%d\n", server_ip, port);
    printf("Chat mode: %s\n", chat_mode ? "enabled" : "disabled");
    printf("Packet loss rate: %d%%\n", loss_rate);

    // Perform three-way handshake
    uint32_t initial_seq = 0, initial_ack = 0;
    perform_three_way_handshake(sockfd, serv_addr, addr_len, &initial_seq, &initial_ack);

    if (chat_mode)
    {
        handle_chat_mode(sockfd, serv_addr, addr_len, initial_seq, initial_ack);
    }
    else
    {
        send_file(sockfd, serv_addr, addr_len, initial_seq, initial_ack, input_file, output_file);
    }

    close(sockfd);
    if (log_file != NULL)
        fclose(log_file);

    return 0;
}

void setup_client_socket(int *sockfd, char *server_ip, int port, struct sockaddr_in *serv_addr)
{
    *sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (*sockfd < 0)
    {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    memset(serv_addr, 0, sizeof(*serv_addr));
    serv_addr->sin_family = AF_INET;
    serv_addr->sin_port = htons(port);

    if (inet_pton(AF_INET, server_ip, &serv_addr->sin_addr) <= 0)
    {
        perror("Invalid address/Address not supported");
        exit(EXIT_FAILURE);
    }
}

void perform_three_way_handshake(int sockfd, struct sockaddr_in serv_addr, socklen_t addr_len,
                                 uint32_t *initial_seq, uint32_t *initial_ack)
{
    // Step 1: Send SYN
    *initial_seq = 1000; // Client's initial sequence number

    struct sham_packet syn_packet;
    memset(&syn_packet, 0, sizeof(syn_packet));
    syn_packet.header.seq_num = *initial_seq;
    syn_packet.header.ack_num = 0;
    syn_packet.header.flags = SYN_FLAG;
    syn_packet.header.window_size = SEND_WINDOW_SIZE;

    sendto(sockfd, &syn_packet, sizeof(syn_packet), 0,
           (struct sockaddr *)&serv_addr, addr_len);

    log_event("SND SYN", syn_packet.header.seq_num, 0, 0, 0);

    // Step 2: Receive SYN-ACK
    struct sham_packet packet;
    recvfrom(sockfd, &packet, sizeof(packet), 0, (struct sockaddr *)&serv_addr, &addr_len);

    if (!(packet.header.flags & (SYN_FLAG | ACK_FLAG)))
    {
        fprintf(stderr, "Expected SYN-ACK packet\n");
        exit(EXIT_FAILURE);
    }

    *initial_ack = packet.header.seq_num + 1;
    log_event("RCV SYN-ACK", packet.header.seq_num, packet.header.ack_num, 0, 0);

    // Step 3: Send ACK
    struct sham_packet ack_packet;
    memset(&ack_packet, 0, sizeof(ack_packet));
    ack_packet.header.seq_num = *initial_seq + 1;
    ack_packet.header.ack_num = *initial_ack;
    ack_packet.header.flags = ACK_FLAG;
    ack_packet.header.window_size = SEND_WINDOW_SIZE;

    sendto(sockfd, &ack_packet, sizeof(ack_packet), 0,
           (struct sockaddr *)&serv_addr, addr_len);

    log_event("SND ACK FOR SYN", 0, ack_packet.header.ack_num, 0, 0);
    printf("Connection established\n");
}

void send_output_filename(int sockfd, struct sockaddr_in serv_addr, socklen_t addr_len,
                          char *output_file, uint32_t seq_num)
{
    struct sham_packet packet;
    memset(&packet, 0, sizeof(packet));
    packet.header.seq_num = seq_num;
    packet.header.ack_num = 0;
    packet.header.flags = 0;
    packet.header.window_size = SEND_WINDOW_SIZE;

    size_t filename_len = strlen(output_file);
    if (filename_len > MAX_PAYLOAD_SIZE)
    {
        filename_len = MAX_PAYLOAD_SIZE;
    }

    memcpy(packet.payload, output_file, filename_len);
    packet.payload_len = filename_len;

    sendto(sockfd, &packet, sizeof(packet), 0,
           (struct sockaddr *)&serv_addr, addr_len);

    log_event("SND FILENAME", packet.header.seq_num, 0, 0, packet.payload_len);

    // Wait for ACK
    struct sham_packet ack_packet;
    recvfrom(sockfd, &ack_packet, sizeof(ack_packet), 0, (struct sockaddr *)&serv_addr, &addr_len);

    if (ack_packet.header.flags & ACK_FLAG)
    {
        log_event("RCV ACK FOR FILENAME", 0, ack_packet.header.ack_num, 0, 0);
    }
}

void send_file(int sockfd, struct sockaddr_in serv_addr, socklen_t addr_len,
               uint32_t initial_seq, uint32_t initial_ack, char *input_file, char *output_file)
{
    // Send output filename first
    send_output_filename(sockfd, serv_addr, addr_len, output_file, initial_seq + 1);

    FILE *file = fopen(input_file, "rb");
    if (file == NULL)
    {
        perror("Failed to open input file");
        return;
    }

    // Get file size
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    fseek(file, 0, SEEK_SET);

    printf("Sending file: %s (%ld bytes)\n", input_file, file_size);

#ifdef DEBUG_SEQUENCE
    printf("DEBUG: Initial seq=%u, filename_len=%zu, data starts at seq=%u\n",
           initial_seq, strlen(output_file), initial_seq + 1 + strlen(output_file));
#endif

    uint32_t seq_num = initial_seq + 1 + strlen(output_file); // Account for filename packet
    uint32_t ack_num = initial_ack;
    uint32_t last_ack_received = initial_ack - 1;

    char buffer[MAX_PAYLOAD_SIZE];
    size_t bytes_read;
    int packet_count = 0;

    // Sliding window implementation
    struct sham_packet window[SEND_WINDOW_SIZE];
    int window_start = 0;
    int window_end = 0;
    int window_size = 0;

    struct timeval timeouts[SEND_WINDOW_SIZE];
    int retry_counts[SEND_WINDOW_SIZE] = {0};

    fd_set read_fds;
    struct timeval timeout;

    while (window_start < window_end || !feof(file))
    {

#ifdef DEBUG_SLIDING_WINDOW
        printf("DEBUG: Window start=%d, end=%d, size=%d, seq_num=%u, last_ack=%u\n",
               window_start, window_end, window_size, seq_num, last_ack_received);
#endif
        // Send packets to fill the window
        while (window_size < SEND_WINDOW_SIZE && !feof(file))
        {
            bytes_read = fread(buffer, 1, MAX_PAYLOAD_SIZE, file);
            if (bytes_read == 0)
                break;
            // DEBUG: Print packet info
#ifdef DEBUG_SLIDING_WINDOW
            printf("DEBUG: Sending packet seq=%u, len=%zu, window_size=%d\n",
                   seq_num, bytes_read, window_size);
#endif

            memset(&window[window_end], 0, sizeof(struct sham_packet));
            window[window_end].header.seq_num = seq_num;
            window[window_end].header.ack_num = ack_num;
            window[window_end].header.flags = 0;
            window[window_end].header.window_size = SEND_WINDOW_SIZE;
            memcpy(window[window_end].payload, buffer, bytes_read);
            window[window_end].payload_len = bytes_read;

            // Simulate packet loss
            if (!should_drop_packet())
            {
                sendto(sockfd, &window[window_end], sizeof(struct sham_packet), 0,
                       (struct sockaddr *)&serv_addr, addr_len);

                log_event("SND DATA", window[window_end].header.seq_num, 0, 0, window[window_end].payload_len);
            }
            else
            {
                log_event("DROP DATA", window[window_end].header.seq_num, 0, 0, window[window_end].payload_len);
            }

            gettimeofday(&timeouts[window_end], NULL);
            retry_counts[window_end] = 1;

            seq_num += bytes_read;
            window_end = (window_end + 1) % SEND_WINDOW_SIZE;
            window_size++;
            packet_count++;
        }

        // Wait for ACKs with timeout
        FD_ZERO(&read_fds);
        FD_SET(sockfd, &read_fds);

        timeout.tv_sec = 0;
        timeout.tv_usec = 500000; // 500ms

        int select_result = select(sockfd + 1, &read_fds, NULL, NULL, &timeout);

        if (select_result > 0 && FD_ISSET(sockfd, &read_fds))
        {
            // Receive ACK
            struct sham_packet ack_packet;
            recvfrom(sockfd, &ack_packet, sizeof(ack_packet), 0, (struct sockaddr *)&serv_addr, &addr_len);

            if (ack_packet.header.flags & ACK_FLAG)
            {
#ifdef DEBUG_SLIDING_WINDOW
                printf("DEBUG: Received ACK=%u, window_size=%u\n",
                       ack_packet.header.ack_num, ack_packet.header.window_size);
#endif
                log_event("RCV ACK", 0, ack_packet.header.ack_num, ack_packet.header.window_size, 0);

                // Update window based on cumulative ACK
                uint32_t ack_value = ack_packet.header.ack_num;

                while (window_size > 0 &&
                       window[window_start].header.seq_num + window[window_start].payload_len <= ack_value)
                {
                    window_start = (window_start + 1) % SEND_WINDOW_SIZE;
                    window_size--;
                }

                last_ack_received = ack_value;
            }
        }
        else if (select_result == 0)
        {
            // Timeout occurred, retransmit all packets in window
            for (int i = 0; i < window_size; i++)
            {
                int index = (window_start + i) % SEND_WINDOW_SIZE;

                // Check if we've exceeded max retries
                if (retry_counts[index] >= MAX_RETRIES)
                {
                    fprintf(stderr, "Max retries exceeded for packet %u\n", window[index].header.seq_num);
                    fclose(file);
                    return;
                }

                // Check if it's time to retransmit this packet
                struct timeval now;
                gettimeofday(&now, NULL);
                long elapsed = (now.tv_sec - timeouts[index].tv_sec) * 1000000 +
                               (now.tv_usec - timeouts[index].tv_usec);

                if (elapsed >= DEFAULT_TIMEOUT)
                {
                    log_event("TIMEOUT", window[index].header.seq_num, 0, 0, 0);

                    // Retransmit
                    if (!should_drop_packet())
                    {
                        sendto(sockfd, &window[index], sizeof(struct sham_packet), 0,
                               (struct sockaddr *)&serv_addr, addr_len);

                        log_event("RETX DATA", window[index].header.seq_num, 0, 0, window[index].payload_len);
                    }
                    else
                    {
                        log_event("DROP DATA", window[index].header.seq_num, 0, 0, window[index].payload_len);
                    }

                    gettimeofday(&timeouts[index], NULL);
                    retry_counts[index]++;
                }
            }
        }
    }

    fclose(file);
    printf("File sent successfully (%d packets)\n", packet_count);

    // Initiate connection termination
    perform_four_way_handshake(sockfd, serv_addr, addr_len, &seq_num, &last_ack_received);
}

void handle_chat_mode(int sockfd, struct sockaddr_in serv_addr, socklen_t addr_len,
                      uint32_t initial_seq, uint32_t initial_ack)
{
    fd_set read_fds;
    char buffer[MAX_PAYLOAD_SIZE];
    uint32_t seq_num = initial_seq + 1; // +1 because we've already sent SYN
    uint32_t ack_num = initial_ack;
    uint16_t current_window = SEND_WINDOW_SIZE;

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
                perform_four_way_handshake(sockfd, serv_addr, addr_len, &seq_num, &ack_num);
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
                   (struct sockaddr *)&serv_addr, addr_len);

            log_event("SND DATA", packet.header.seq_num, 0, 0, packet.payload_len);
            seq_num += msg_len;
        }

        // Check for incoming data
        if (FD_ISSET(sockfd, &read_fds))
        {
            struct sham_packet packet;
            socklen_t len = addr_len;
            int n = recvfrom(sockfd, &packet, sizeof(packet), 0, (struct sockaddr *)&serv_addr, &len);

            if (n < 0)
            {
                perror("recvfrom failed");
                continue;
            }

            // Check for FIN packet
            if (packet.header.flags & FIN_FLAG)
            {
                log_event("RCV FIN", packet.header.seq_num, 0, 0, 0);
                perform_four_way_handshake(sockfd, serv_addr, addr_len, &seq_num, &ack_num);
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
                    printf("Peer: %s", packet.payload);  // Display the received message
                    fflush(stdout);  // Force output to appear immediately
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
                       (struct sockaddr *)&serv_addr, addr_len);

                log_event("SND ACK", 0, ack_packet.header.ack_num, ack_packet.header.window_size, 0);
            }
            else
            {
                // Out of order or duplicate packet - send ACK for last in-order byte
                struct sham_packet ack_packet;
                memset(&ack_packet, 0, sizeof(ack_packet));
                ack_packet.header.seq_num = seq_num;
                ack_packet.header.ack_num = ack_num; // ACK for last in-order byte
                ack_packet.header.flags = ACK_FLAG;
                ack_packet.header.window_size = current_window;

                sendto(sockfd, &ack_packet, sizeof(ack_packet), 0,
                       (struct sockaddr *)&serv_addr, addr_len);

                log_event("SND DUP ACK", 0, ack_packet.header.ack_num, ack_packet.header.window_size, 0);
            }
        }
    }
}

void perform_four_way_handshake(int sockfd, struct sockaddr_in serv_addr, socklen_t addr_len,
                                uint32_t *seq_num, uint32_t *ack_num)
{
    // Step 1: Send FIN
    struct sham_packet fin_packet;
    memset(&fin_packet, 0, sizeof(fin_packet));
    fin_packet.header.seq_num = *seq_num;
    fin_packet.header.ack_num = *ack_num;
    fin_packet.header.flags = FIN_FLAG;
    fin_packet.header.window_size = SEND_WINDOW_SIZE;

    sendto(sockfd, &fin_packet, sizeof(fin_packet), 0,
           (struct sockaddr *)&serv_addr, addr_len);

    log_event("SND FIN", fin_packet.header.seq_num, 0, 0, 0);

    // Step 2: Receive ACK for our FIN
    struct sham_packet ack_packet;
    recvfrom(sockfd, &ack_packet, sizeof(ack_packet), 0, (struct sockaddr *)&serv_addr, &addr_len);

    if (ack_packet.header.flags & ACK_FLAG && ack_packet.header.ack_num == *seq_num + 1)
    {
        log_event("RCV ACK FOR FIN", 0, ack_packet.header.ack_num, 0, 0);
    }

    // Step 3: Receive FIN from server
    struct sham_packet fin_packet2;
    recvfrom(sockfd, &fin_packet2, sizeof(fin_packet2), 0, (struct sockaddr *)&serv_addr, &addr_len);

    if (fin_packet2.header.flags & FIN_FLAG)
    {
        log_event("RCV FIN", fin_packet2.header.seq_num, 0, 0, 0);

        // Step 4: Send final ACK
        struct sham_packet final_ack_packet;
        memset(&final_ack_packet, 0, sizeof(final_ack_packet));
        final_ack_packet.header.seq_num = *seq_num + 1;
        final_ack_packet.header.ack_num = fin_packet2.header.seq_num + 1;
        final_ack_packet.header.flags = ACK_FLAG;
        final_ack_packet.header.window_size = SEND_WINDOW_SIZE;

        sendto(sockfd, &final_ack_packet, sizeof(final_ack_packet), 0,
               (struct sockaddr *)&serv_addr, addr_len);

        log_event("SND ACK", 0, final_ack_packet.header.ack_num, 0, 0);
    }

    printf("Connection closed gracefully\n");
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