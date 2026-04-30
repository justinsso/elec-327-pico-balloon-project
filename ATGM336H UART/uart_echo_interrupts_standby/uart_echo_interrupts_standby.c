/*
 * Picoballoon GPS bring-up firmware (MSPM0G3507).
 *
 * What this does
 *   - UART_0 (PA10/PA11) -> XDS-110 backchannel.  We use it for printf-
 *     style debug output to a host serial terminal.  It does NOT echo
 *     the original example any more.
 *   - UART_1 (PA8/PA9)   -> ATGM336H GPS module.  Each received byte is
 *     fed into the gps_uart line buffer from the RX ISR.  When a full
 *     '\n'-terminated NMEA sentence has accumulated, the main loop
 *     drains it and runs gps_process_line() (minmea-backed parser).
 *   - LED1 on PA0 toggles whenever we successfully parse an RMC fix,
 *     so you can see "GPS is talking" without a serial terminal.
 *
 * What you still need to do in SysConfig before building (see
 * syscfg_changes.md for the exact clicks):
 *   1. Add a second UART instance, name it UART_1, peripheral UART1.
 *   2. Pins: PA8 (TX) / PA9 (RX).  Clock: MCLK or BUSCLK.  Baud 9600.
 *   3. Enable the RX interrupt on UART_1.
 *
 * If your SysConfig hasn't been updated yet, this file will fail to
 * compile because UART_1_INST and friends are undefined - that's the
 * intended hand-shake between the SW and HW config layers.
 */

#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <string.h>
#include <stdio.h>

#include "ti_msp_dl_config.h"

#include "gps_uart.h"
#include "gps_parse.h"

/* ----------------------- UART0 debug print helpers ---------------------- */

/* Blocking single-byte transmit on UART_0 (debug backchannel). */
static void debug_putc(char c)
{
    while (!DL_UART_Main_isTXFIFONotFull(UART_0_INST)) {
        /* spin */
    }
    DL_UART_Main_transmitData(UART_0_INST, (uint8_t)c);
}

static void debug_puts(const char *s)
{
    while (*s) {
        if (*s == '\n') {
            debug_putc('\r');
        }
        debug_putc(*s++);
    }
}

static void debug_printf(const char *fmt, ...)
{
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n > 0) {
        debug_puts(buf);
    }
}

/* ------------------------------ main ------------------------------------ */

int main(void)
{
    SYSCFG_DL_init();

    /* GPS RX interrupt. UART_0 stays TX-only for debug; we no longer
     * need UART_0's RX interrupt, but enabling it is harmless. */
    NVIC_ClearPendingIRQ(UART_1_INST_INT_IRQN);
    NVIC_EnableIRQ(UART_1_INST_INT_IRQN);

    gps_uart_reset();
    gps_parse_reset();

    debug_puts("\n[boot] MSPM0 GPS bring-up online.\n");
    debug_puts("[boot] Waiting for NMEA on UART_1 (PA8/PA9, 9600 8N1)...\n");

    while (1) {
        if (gps_uart_line_ready()) {
            char line[GPS_UART_LINE_MAX];
            size_t n = gps_uart_take_line(line, sizeof line);
            if (n > 0) {
                gps_parse_result_t r = gps_process_line(line);

                switch (r) {
                case GPS_PARSE_OK_RMC: {
                    DL_GPIO_togglePins(GPIO_LEDS_PORT,
                        GPIO_LEDS_USER_LED_1_PIN);
                    gps_fix_t fix;
                    gps_get_fix(&fix);
                    debug_printf(
                        "[rmc] valid=%d  lat=%.5f  lon=%.5f  spd=%.1fkn  "
                        "%02d:%02d:%02d  %02d/%02d/%04d\n",
                        (int)fix.valid,
                        (double)fix.latitude_deg,
                        (double)fix.longitude_deg,
                        (double)fix.speed_knots,
                        fix.hours, fix.minutes, fix.seconds,
                        fix.day, fix.month, fix.year);
                    break;
                }
                case GPS_PARSE_OK_GGA: {
                    gps_fix_t fix;
                    gps_get_fix(&fix);
                    debug_printf(
                        "[gga] q=%d  sats=%d  alt=%.1fm\n",
                        fix.fix_quality,
                        fix.satellites_tracked,
                        (double)fix.altitude_m);
                    break;
                }
                case GPS_PARSE_BAD:
                    debug_printf("[bad] %s\n", line);
                    break;
                case GPS_PARSE_IGNORED:
                default:
                    /* Comment this out if you want quieter logs. */
                    debug_printf("[skip] %s\n", line);
                    break;
                }

                uint32_t ovf = gps_uart_overflow_count();
                static uint32_t s_last_ovf = 0;
                if (ovf != s_last_ovf) {
                    debug_printf("[warn] line overflow count = %lu\n",
                                 (unsigned long)ovf);
                    s_last_ovf = ovf;
                }
            }
        } else {
            /* Idle until the next byte wakes us. */
            __WFI();
        }
    }
}

/* ---------------- UART_1 (GPS) RX interrupt ----------------------------- */

void UART_1_INST_IRQHandler(void)
{
    switch (DL_UART_Main_getPendingInterrupt(UART_1_INST)) {
    case DL_UART_MAIN_IIDX_RX:
        gps_uart_feed_byte(DL_UART_Main_receiveData(UART_1_INST));
        break;
    default:
        break;
    }
}

/* ---------------- UART_0 (debug) RX interrupt --------------------------- *
 *
 * Kept as a no-op so that if the SysConfig still has UART_0's RX IRQ
 * enabled (it does, in the original example), we don't take an
 * unhandled-interrupt fault. We don't actually consume the input.
 */
void UART_0_INST_IRQHandler(void)
{
    switch (DL_UART_Main_getPendingInterrupt(UART_0_INST)) {
    case DL_UART_MAIN_IIDX_RX:
        (void)DL_UART_Main_receiveData(UART_0_INST);  /* discard */
        break;
    default:
        break;
    }
}
