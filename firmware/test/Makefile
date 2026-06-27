# Host-side unit tests for the (hardware-independent) control law.
# Runs on your PC — no STM32 toolchain needed.
#   make        build + run
#   make clean
CC      ?= cc
CFLAGS  := -I../inc -Wall -Wextra -O2
SRC     := test_control.c ../src/control.c
BIN     := test_control

.PHONY: all clean
all: $(BIN)
	./$(BIN)

$(BIN): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(BIN) -lm

clean:
	rm -f $(BIN)
