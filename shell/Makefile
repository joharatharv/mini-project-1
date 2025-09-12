# shell/Makefile — build ./shell.out from sources in shell/src using headers in shell/include

# Directories (relative to this Makefile)
SRC_DIR   := src
INC_DIR   := include
BUILD_DIR := build
BIN       := ../shell.out   # write binary to repo root so test.py can find ./shell.out

# Compiler & Flags (POSIX-only as required)
CC      := gcc
CFLAGS  := -std=c99 -D_POSIX_C_SOURCE=200809L -D_XOPEN_SOURCE=700 \
           -Wall -Wextra -Werror -Wno-unused-parameter -fno-asm \
           -I$(INC_DIR)
LDFLAGS :=

# Sources and Objects
SRCS := $(wildcard $(SRC_DIR)/*.c)
OBJS := $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(SRCS))

# Default target
.PHONY: all
all: $(BIN)

# Link
$(BIN): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $(BIN) $(LDFLAGS)

# Compile
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# Ensure build dir exists
$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

# Clean build artifacts
.PHONY: clean
clean:
	@rm -rf $(BUILD_DIR) $(BIN)
