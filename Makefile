CC := gcc
CFLAGS := -Wall -Wextra -Wpedantic -std=c11 -Iinclude
LDFLAGS :=

BIN_DIR := bin
TARGET := $(BIN_DIR)/traffic_sim

SRC := main.c config.c ipc.c src/controller.c src/emergency.c

.PHONY: all run clean

all: $(TARGET)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

$(TARGET): $(SRC) | $(BIN_DIR)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET) $(LDFLAGS)

run: $(TARGET)
	./$(TARGET) settings.txt

clean:
	rm -f $(TARGET) traffic_sim run test_controller emergency_direction
	rmdir $(BIN_DIR) 2>/dev/null || true
