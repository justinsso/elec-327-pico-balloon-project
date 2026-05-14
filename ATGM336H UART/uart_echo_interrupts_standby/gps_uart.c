/*
 * gps_uart.c -- see gps_uart.h for design notes.
 */

#include "gps_uart.h"

#include <string.h>

/* Producer-side accumulator (only the ISR writes here). */
static volatile char     s_accum[GPS_UART_LINE_MAX];
static volatile size_t   s_accum_idx = 0;
/* Set when a line has overflowed the buffer; remaining bytes up to the
 * next '\n' are then discarded so we don't promote garbage as a line. */
static volatile bool     s_line_tainted = false;

/* Ready slot. Producer writes here only while s_line_ready == false;
 * consumer reads here only while s_line_ready == true. */
static volatile char     s_ready[GPS_UART_LINE_MAX];
static volatile bool     s_line_ready = false;

static volatile uint32_t s_overflow_count = 0;

void gps_uart_reset(void)
{
    s_accum_idx       = 0;
    s_line_tainted    = false;
    s_line_ready      = false;
    s_overflow_count  = 0;
    s_accum[0]        = '\0';
    s_ready[0]        = '\0';
}

void gps_uart_feed_byte(uint8_t b)
{
    /* Drop CR; treat LF as line terminator. */
    if (b == '\r') {
        return;
    }

    if (b == '\n') {
        if (s_line_tainted) {
            /* End of an overflowed line. Reset and continue cleanly. */
            s_line_tainted = false;
            s_accum_idx    = 0;
            return;
        }
        if (s_accum_idx == 0) {
            /* Empty line - ignore. */
            return;
        }
        if (s_line_ready) {
            /* Consumer hasn't drained the previous line. Drop this one. */
            s_overflow_count++;
            s_accum_idx = 0;
            return;
        }
        /* Promote accumulator -> ready slot. */
        size_t n = s_accum_idx;
        for (size_t i = 0; i < n; i++) {
            s_ready[i] = s_accum[i];
        }
        s_ready[n]   = '\0';
        s_accum_idx  = 0;
        s_line_ready = true;
        return;
    }

    /* Tainted line: drop everything until the next '\n'. */
    if (s_line_tainted) {
        return;
    }

    if (s_accum_idx < (GPS_UART_LINE_MAX - 1)) {
        s_accum[s_accum_idx++] = (char)b;
    } else {
        /* Overflow: count once, taint the line so the rest is dropped
         * until '\n', and reset the accumulator. */
        s_overflow_count++;
        s_line_tainted = true;
        s_accum_idx    = 0;
    }
}

bool gps_uart_line_ready(void)
{
    return s_line_ready;
}

size_t gps_uart_take_line(char *out, size_t out_len)
{
    if (!s_line_ready || out == NULL || out_len == 0) {
        return 0;
    }

    /* strlen on a volatile array - walk it manually. */
    size_t n = 0;
    while (n < (GPS_UART_LINE_MAX - 1) && s_ready[n] != '\0') {
        n++;
    }

    if (n + 1 > out_len) {
        /* Caller's buffer is too small. Still clear the flag so the
         * producer keeps flowing. */
        s_line_ready = false;
        return 0;
    }

    for (size_t i = 0; i < n; i++) {
        out[i] = s_ready[i];
    }
    out[n] = '\0';

    s_line_ready = false;
    return n;
}

uint32_t gps_uart_overflow_count(void)
{
    return s_overflow_count;
}
