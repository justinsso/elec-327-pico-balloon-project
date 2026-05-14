# Host-PC test build for gps_uart + gps_parse + minmea.
# If `make` complains, use ./build.sh instead -- OneDrive has been
# known to truncate this Makefile mid-sync on this workstation.

CC      ?= gcc
SRC_DIR := ../uart_echo_interrupts_standby

SRCS := \
    test_gps_pc.c \
    $(SRC_DIR)/gps_uart.c \
    $(SRC_DIR)/gps_parse.c \
    $(SRC_DIR)/minmea.c

CFLAGS  := -std=c99 -Wall -Wextra -O2 -g -D_GNU_SOURCE -I$(SRC_DIR)
LDFLAGS := -lm

test_gps_pc: $(SRCS)
	$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDFLAGS)

run: test_gps_pc
	./test_gps_pc

clean:
	rm -f test_gps_pc

.PHONY: run clean
