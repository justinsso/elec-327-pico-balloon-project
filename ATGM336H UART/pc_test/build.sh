#!/bin/bash
# Tiny standalone build+run script for the PC test harness.
# Use this if `make` is misbehaving (OneDrive sync sometimes truncates
# the Makefile mid-write on this project).
#
# Usage:  bash build.sh         # build and run
#         bash build.sh build   # build only

set -e

SRC_DIR="../uart_echo_interrupts_standby"

CFLAGS=(-std=c99 -Wall -Wextra -O2 -g -D_GNU_SOURCE -I"$SRC_DIR")
LDFLAGS=(-lm)

SRCS=(
    test_gps_pc.c
    "$SRC_DIR/gps_uart.c"
    "$SRC_DIR/gps_parse.c"
    "$SRC_DIR/minmea.c"
)

echo "[build] gcc ${CFLAGS[*]} -o test_gps_pc ${SRCS[*]} ${LDFLAGS[*]}"
gcc "${CFLAGS[@]}" -o test_gps_pc "${SRCS[@]}" "${LDFLAGS[@]}"
echo "[build] OK -> ./test_gps_pc"

if [ "${1:-run}" = "run" ]; then
    echo "[run]"
    ./test_gps_pc
fi
