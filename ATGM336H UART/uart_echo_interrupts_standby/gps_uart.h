/*
 * gps_uart.h
 *
 * Line-oriented receive buffer for an NMEA-emitting GPS module.
 *
 * Pure C, no MCU/SDK dependencies, so this module can be built and
 * unit-tested on a host PC (see pc_test/test_gps_pc.c) and dropped
 * straight into the MSPM0 firmware.
 *
 * Ownership model:
 *   - gps_uart_feed_byte() is the producer. Designed to be called from
 *     the UART RX ISR, but works fine from a polling loop too.
 *   - gps_uart_line_ready() / gps_uart_take_line() are the consumer side.
 *     Designed to be called from the main loop.
 *
 * Concurrency model: single producer (ISR), single consumer (main).
 * Synchronisation is via the volatile s_line_ready flag — no critical
 * sections required, because the ISR only writes into the "ready" slot
 * while the flag is false, and the main loop only reads from it while
 * the flag is true.
 */

#ifndef GPS_UART_H
#define GPS_UART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef GPS_UART_LINE_MAX
/* NMEA 0183 caps a sentence at 82 chars including $ and CRLF. 128 leaves
 * comfortable margin for the proprietary $PMTK / $PCAS extensions some
 * modules emit. */
#define GPS_UART_LINE_MAX 128
#endif

/* Reset internal state. Safe to call at any time, but should be called
 * once at boot before the RX ISR is enabled. */
void gps_uart_reset(void);

/* Append one received byte to the line accumulator.
 *
 * On '\n' the accumulator is nul-terminated and promoted to the "ready"
 * slot, and the line-ready flag is raised. '\r' is silently dropped so
 * that CRLF and LF-only inputs both work. Empty lines are ignored.
 *
 * If the consumer hasn't drained the previous line by the time another
 * '\n' arrives, the new line is dropped and the overflow counter is
 * bumped. If the accumulator fills before a '\n' arrives, the partial
 * line is dropped and the overflow counter is bumped.
 *
 * Non-blocking, no allocation, ISR-safe. */
void gps_uart_feed_byte(uint8_t b);

/* True if a complete line is waiting to be consumed. */
bool gps_uart_line_ready(void);

/* If a line is ready, copy it (nul-terminated) into `out` and clear the
 * ready flag. Returns the length of the copied line (excluding the nul),
 * or 0 if no line was ready or `out_len` was too small.
 *
 * NOTE: even if `out_len` is too small, the ready flag is still cleared,
 * so the producer (ISR) is not blocked by an under-sized consumer. */
size_t gps_uart_take_line(char *out, size_t out_len);

/* Diagnostic counter for lines that were truncated or dropped because
 * the consumer was too slow or the line exceeded GPS_UART_LINE_MAX. */
uint32_t gps_uart_overflow_count(void);

#ifdef __cplusplus
}
#endif

#endif /* GPS_UART_H */
