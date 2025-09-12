CC = gcc
CFLAGS = -Wall -Wextra -std=c99
LDFLAGS = -lcrypto

# Detect OS and set appropriate flags
UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Darwin)
    # macOS
    OPENSSL_PREFIX = $(shell brew --prefix openssl)
    CFLAGS += -I$(OPENSSL_PREFIX)/include
    LDFLAGS += -L$(OPENSSL_PREFIX)/lib
endif

# Targets
all: client server

client: client.c sham.h
	$(CC) $(CFLAGS) -o client client.c $(LDFLAGS)

server: server.c sham.h
	$(CC) $(CFLAGS) -o server server.c $(LDFLAGS)

clean:
	rm -f client server server_log.txt client_log.txt

.PHONY: all clean