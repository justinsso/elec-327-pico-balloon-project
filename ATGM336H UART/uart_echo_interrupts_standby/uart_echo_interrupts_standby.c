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

#include <ti/devices/msp/msp.h>
#include <ti/driverlib/driverlib.h>
#include <ti/driverlib/m0p/dl_core.h>

#include "ti_msp_dl_config.h"

#include "gps_uart.h"
#include "gps_parse.h"
#include "queue.h"

/* ---------- DEBUG INSTRUMENTATION (remove once GPS is verified) --------- */
/* Incremented inside UART_1 RX ISR; main loop prints it periodically.
 * If this stays at 0 forever, no bytes are reaching PA9 -> wiring/J14
 * problem. If it climbs but no [gga]/[rmc] lines appear, bytes ARE
 * arriving but the parser is rejecting them (likely baud mismatch). */
static volatile uint32_t g_uart1_bytes_seen = 0;
/* ------------------------------------------------------------------------ */

/* ----------------------- UART0 debug print helpers ---------------------- */

/* non-locking single-byte transmit on UART_1 (debug backchannel). */

uint8_t debug_msg_buf[256];
volatile Queue debug_msg;

void enqueue_char(uint8_t in) {
    enqueue(&debug_msg, in);
    // If TX is idle, prime the pump — write directly into the FIFO.
    // The TX interrupt will take over from here and drain the rest.
    if (!DL_UART_Main_isTXFIFOFull(UART_DEBUG_INST)) {
        uint8_t b = dequeue(&debug_msg);
        DL_UART_Main_transmitData(UART_DEBUG_INST, b);
    }
    DL_UART_Main_enableInterrupt(UART_DEBUG_INST, DL_UART_MAIN_INTERRUPT_TX);
}

static void debug_putc(char c)
{
    while (debug_msg.size >= debug_msg.capacity); //wait for queue to empty
    enqueue_char((uint8_t)c);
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

static void debug_puts_len(const char *s, size_t len)
{
    while (len--) {
        if (*s == '\n') {
            debug_putc('\r');
        }
        debug_putc(*s++);
    }
}

static void debug_printf(const char *fmt, ...)
{
    char buf[256];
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

    //start queue needed for non-blocking debug
    init_queue(&debug_msg, 256, debug_msg_buf);

    //set up interrupt from recieving GPS NMEA data
    NVIC_ClearPendingIRQ(UART_GPS_INST_INT_IRQN);
    NVIC_EnableIRQ(UART_GPS_INST_INT_IRQN);

    NVIC_ClearPendingIRQ(UART_DEBUG_INST_INT_IRQN);
    NVIC_EnableIRQ(UART_DEBUG_INST_INT_IRQN);

    DL_GPIO_clearPins(GPIO_PORT, GPIO_GPS_PWR_PIN);

    //reset GPS module
    DL_GPIO_clearPins(GPIO_PORT, GPIO_GPS_RST_PIN);
    delay_cycles(3200000);
    DL_GPIO_setPins(GPIO_PORT, GPIO_GPS_RST_PIN);

    gps_uart_reset();
    gps_parse_reset();

    debug_puts("\n[boot] MSPM0 GPS bring-up online.\n");
    debug_puts("[boot] Waiting for NMEA on UART_GPS (UART3)\n");

    while (1) {
        if (gps_uart_line_ready()) {
            char line[GPS_UART_LINE_MAX];
            size_t n = gps_uart_take_line(line, sizeof line);
            // debug_puts("[diag] NMEA line: ");
            // debug_puts_len(line, n);
            // debug_puts("\n");
            if (n > 0) {
                gps_parse_result_t r = gps_process_line(line);

                switch (r) {
                case GPS_PARSE_OK_RMC: {
                    DL_GPIO_togglePins(GPIO_PORT,
                        GPIO_DEBUG_LED_PIN);
                    gps_fix_t fix;
                    gps_get_fix(&fix);
                    /* TI compact printf has no %f. Print lat/lon as
                     * scaled integers: degrees and 100000ths-of-degree. */

                     //in the tracker, will we want to use floats?
                     //also calculations don't work exactly, but the integer portion is at least correct
                     //split long printf into multiple since one large printf causes weird issues where data gets mangled
                    long lat_scaled = (long)(fix.latitude_deg  * 100000.0);
                    long lon_scaled = (long)(fix.longitude_deg * 100000.0);
                    long spd_scaled = (long)(fix.speed_knots   * 10.0);
                    debug_printf(
                        "[rmc] valid=%d, %d:%d:%d  %d/%d/%d",
                        (int)fix.valid,
                        fix.hours, fix.minutes, fix.seconds,
                        fix.day, fix.month, fix.year);
                    debug_printf(
                        "  lon=%d.%05d",
                        (int)(lon_scaled / 100000),
                        (int)(lon_scaled < 0 ? -lon_scaled % 100000
                                             :  lon_scaled % 100000));
                    debug_printf(
                        "  lat=%d.%05d",
                        (int)(lat_scaled / 100000),
                        (int)(lat_scaled < 0 ? -lat_scaled % 100000
                                             :  lat_scaled % 100000));
                    debug_printf(
                        "  spd=%d.%dkn\n",
                        (int)(spd_scaled / 10),
                        (int)(spd_scaled < 0 ? -spd_scaled % 10
                                             :  spd_scaled % 10));
                    
                    char gridsquare[7];
                    gps_grid_square(fix.latitude_deg, fix.longitude_deg, gridsquare);
                    debug_puts("Grid Square: ");
                    debug_puts(gridsquare);
                    debug_puts("\n");
                    break;
                    //add grid square calculation later: https://ham.stackexchange.com/questions/221/how-can-one-convert-from-lat-long-to-grid-square
                }
                case GPS_PARSE_OK_GGA: {
                    gps_fix_t fix;
                    gps_get_fix(&fix);
                    long alt_scaled = (long)(fix.altitude_m * 10.0);
                    debug_printf(
                        "[gga] q=%d  sats=%d  alt=%d.%dm\n",
                        fix.fix_quality,
                        fix.satellites_tracked,
                        (int)(alt_scaled / 10),
                        (int)(alt_scaled < 0 ? -alt_scaled % 10
                                             :  alt_scaled % 10));
                    break;
                }
                case GPS_PARSE_BAD:
                    debug_printf("[bad] %s\n", line);
                    break;
                case GPS_PARSE_IGNORED:
                default:
                    /* Suppressed: too verbose at 9600 baud and causes
                     * line-buffer overflow on the GPS side. Re-enable
                     * if you want to see every NMEA sentence. */
                    /* debug_printf("[skip] %s\n", line); */
                    break;
                }

                uint32_t ovf = gps_uart_overflow_count();
                static uint32_t s_last_ovf = 0;
                if (ovf != s_last_ovf) {
                    debug_printf("[warn] line overflow count = %d\n",
                                 (int)ovf);
                    s_last_ovf = ovf;
                }
            }
        } else {
            /* DEBUG: while idle, periodically print the UART_1 byte counter
             * so we can see whether bytes are arriving at all. Replace with
             * __WFI() once the GPS path is verified. */
            static uint32_t s_idle_spin = 0;
            static uint32_t s_last_count_printed = 0xFFFFFFFFu;
            s_idle_spin++;
            if (s_idle_spin >= 2000000u) {  /* ~a second or two of spin */
                s_idle_spin = 0;
                uint32_t cur = g_uart1_bytes_seen;
                if (cur != s_last_count_printed) {
                    debug_printf("[diag] uart1_bytes_seen = %d\n",
                                 (int)cur);
                    s_last_count_printed = cur;
                }
            }
        }
    }
}

/* ---------------- GPS RX interrupt ----------------------------- */

void UART_GPS_INST_IRQHandler(void)
{
    switch (DL_UART_Main_getPendingInterrupt(UART_GPS_INST)) {
    case DL_UART_MAIN_IIDX_RX: {
        while (!DL_UART_Main_isRXFIFOEmpty(UART_GPS_INST)){ //if there's something still in the FIFO
            uint8_t b = DL_UART_Main_receiveData(UART_GPS_INST); //drain the data and feed it to the parser
            g_uart1_bytes_seen++;
            gps_uart_feed_byte(b);
        }
        break;
    }
    default:
        break;
    }
}

void UART_DEBUG_INST_IRQHandler(void)
{
    switch (DL_UART_Main_getPendingInterrupt(UART_DEBUG_INST)) {
    case DL_UART_MAIN_IIDX_TX: {
        // Drain as many bytes as the TX FIFO can accept right now.
        while (!DL_UART_Main_isTXFIFOFull(UART_DEBUG_INST)) {
            if (debug_msg.size==0) { //if queue empty
                // Queue empty — disable TX interrupt until producer re-enables it
                DL_UART_Main_disableInterrupt(UART_DEBUG_INST, DL_UART_MAIN_INTERRUPT_TX);
                break;
            }
            DL_UART_Main_transmitData(UART_DEBUG_INST, dequeue(&debug_msg));
        }
        break;
    }
    default:
        break;
    }
}
