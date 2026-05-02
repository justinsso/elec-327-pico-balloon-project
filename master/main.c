/*
 * Pico balloon master firmware - integrated flight loop skeleton.
 *
 * This is the merge of the two subsystem prototypes:
 *   - ATGM336H UART/uart_echo_interrupts_standby/  (GPS over UART_1)
 *   - si5351_I2C_CCS/                              (Si5351 radio over I2C)
 *
 * It does NOT yet have:
 *   - ADC battery / temperature read (waiting on teammate's branch)
 *   - The actual transmit-decision logic for flight (when to key the radio,
 *     what frequency, what payload).  That belongs in flight_loop() below.
 *
 * Hardware map (see master.syscfg for full pin list):
 *   UART_0   PA10/PA11  XDS-110 debug backchannel (printf)
 *   UART_1   PA8/PA9    ATGM336H GPS, 9600 8N1, RX-interrupt driven
 *   I2C      PA17/PA18  Si5351 clock generator (radio)
 *   LED1     PA0        Heartbeat / "GPS sentence parsed"
 *   USER     PA15       General-purpose test pin
 *   SWD      PA19/PA20  Debug probe
 */

#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <string.h>
#include <stdio.h>

#include "ti_msp_dl_config.h"

#include "gps_uart.h"
#include "gps_parse.h"
#include "si5351lib.h"

/* ---------------- Configuration knobs ---------------------------------- */

/* Set to 1 only when the Si5351 board is actually wired to the I2C bus.
 *
 * If the Si5351 is absent, the I2C lines (PA17/PA18) have no pullups, so
 * SCL/SDA float low and any I2C transaction the controller starts never
 * completes. si5351lib.c busy-waits for I2C IDLE after each register
 * write, so calling radio_init() with no hardware HANGS THE FIRMWARE
 * before main() ever reaches the GPS read loop.
 *
 * Leave at 0 for GPS-only bench testing. Set to 1 once the radio board
 * is plugged in (or the I2C bus has external pullups). */
#define HAS_SI5351           0

/* Radio base frequency (Hz). 14.078 MHz = 20 m WSPR sub-band, matching
 * what the si5351 prototype was set to. Adjust per your flight plan.
 * Ignored when HAS_SI5351 == 0. */
#define RADIO_BASE_FREQ_HZ   14078000u

/* Set to 1 to leave the radio output continuously on after init, like the
 * si5351 prototype did. Set to 0 once you have real key-up logic in
 * flight_loop(). Ignored when HAS_SI5351 == 0. */
#define RADIO_CONTINUOUS_TX  1

/* ---------------- DEBUG INSTRUMENTATION (remove once flight-ready) ----- *
 * Bytes-seen counter is incremented in the GPS RX ISR.  Useful when
 * bringing up new boards: if it never increments, GPS isn't wired right. */
static volatile uint32_t g_uart1_bytes_seen = 0;

/* ---------------- UART_0 debug printf helpers -------------------------- */

static void debug_putc(char c)
{
    while (DL_UART_Main_isTXFIFOFull(UART_0_INST)) { /* spin */ }
    DL_UART_Main_transmitData(UART_0_INST, (uint8_t)c);
}

static void debug_puts(const char *s)
{
    while (*s) {
        if (*s == '\n') debug_putc('\r');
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
    if (n > 0) debug_puts(buf);
}

/* ---------------- Flight loop (the part you keep editing) -------------- *
 *
 * Called once per parsed GPS fix.  This is where the actual flight
 * behaviour lives: decide whether to transmit, what payload to encode,
 * whether to sleep, whether to log, etc.
 *
 * For now it just blinks LED1 and prints the fix.  Replace the body with
 * the real flight logic as the project comes together.
 *
 * TODO(adc): once the ADC branch is merged, read battery / temperature
 * here and include them in the transmit decision.
 */
static void flight_loop_on_rmc(const gps_fix_t *fix)
{
    DL_GPIO_togglePins(GPIO_LEDS_PORT, GPIO_LEDS_USER_LED_1_PIN);

    long lat_scaled = (long)(fix->latitude_deg  * 100000.0);
    long lon_scaled = (long)(fix->longitude_deg * 100000.0);
    debug_printf("[fix] valid=%d  lat=%ld.%05ld  lon=%ld.%05ld  %d/%d/%d %d:%d:%d\n",
                 (int)fix->valid,
                 lat_scaled / 100000,
                 (lat_scaled < 0 ? -lat_scaled : lat_scaled) % 100000,
                 lon_scaled / 100000,
                 (lon_scaled < 0 ? -lon_scaled : lon_scaled) % 100000,
                 fix->day, fix->month, fix->year,
                 fix->hours, fix->minutes, fix->seconds);

    /* TODO(flight): if we have a valid fix and battery > threshold and
     * we haven't transmitted in N seconds, key the radio with an
     * encoded position packet. */
}

static void flight_loop_on_gga(const gps_fix_t *fix)
{
    long alt_scaled = (long)(fix->altitude_m * 10.0);
    debug_printf("[alt] q=%d sats=%d alt=%ld.%dm\n",
                 fix->fix_quality, fix->satellites_tracked,
                 alt_scaled / 10,
                 (int)((alt_scaled < 0 ? -alt_scaled : alt_scaled) % 10));
}

/* ---------------- main ------------------------------------------------- */

int main(void)
{
    SYSCFG_DL_init();

    /* GPS UART RX wakeup interrupt */
    NVIC_ClearPendingIRQ(UART_1_INST_INT_IRQN);
    NVIC_EnableIRQ(UART_1_INST_INT_IRQN);

    gps_uart_reset();
    gps_parse_reset();

    debug_puts("\n[boot] picoballoon master fw online.\n");
    debug_puts("[boot] GPS on UART_1 (PA8/PA9, 9600 8N1)\n");

#if HAS_SI5351
    debug_puts("[boot] Si5351 on I2C (PA17 SCL / PA18 SDA)\n");

    /* Si5351 power-up settling (matches the si5351 prototype) */
    delay_cycles(3200000);

    /* Bring up the radio. radio_init() configures the PLL/MultiSynths
     * for the requested frequency; start_output() actually enables the
     * CLK output pin. */
    radio_init(RADIO_BASE_FREQ_HZ);
#if RADIO_CONTINUOUS_TX
    start_output();
    debug_printf("[radio] continuous output @ %d Hz\n",
                 (int)RADIO_BASE_FREQ_HZ);
#else
    debug_puts("[radio] initialised, output gated by flight loop\n");
#endif
#else
    debug_puts("[boot] HAS_SI5351=0  -- radio init SKIPPED (no hardware)\n");
#endif

    /* Main GPS-driven loop. Each completed NMEA line is handed to the
     * parser; on a successful RMC/GGA we run the flight-loop hook. */
    while (1) {
        if (gps_uart_line_ready()) {
            char line[GPS_UART_LINE_MAX];
            size_t n = gps_uart_take_line(line, sizeof line);
            if (n > 0) {
                gps_parse_result_t r = gps_process_line(line);
                gps_fix_t fix;
                gps_get_fix(&fix);

                switch (r) {
                case GPS_PARSE_OK_RMC:
                    flight_loop_on_rmc(&fix);
                    break;
                case GPS_PARSE_OK_GGA:
                    flight_loop_on_gga(&fix);
                    break;
                case GPS_PARSE_BAD:
                    debug_printf("[bad] %s\n", line);
                    break;
                case GPS_PARSE_IGNORED:
                default:
                    /* Sentence we don't care about (GSA, GSV, etc.) */
                    break;
                }
            }
        } else {
            /* TODO(flight): replace this idle period with __WFI() once
             * the bring-up debug prints below are no longer useful.
             * STANDBY0 is already configured in SysConfig, so the MCU
             * will deep-sleep once the firmware actually waits.        */
            static uint32_t s_idle_spin = 0;
            static uint32_t s_last_printed = 0xFFFFFFFFu;
            if (++s_idle_spin >= 2000000u) {
                s_idle_spin = 0;
                uint32_t cur = g_uart1_bytes_seen;
                if (cur != s_last_printed) {
                    debug_printf("[diag] gps_bytes_seen=%d\n", (int)cur);
                    s_last_printed = cur;
                }
            }
        }
    }
}

/* ---------------- IRQ handlers ---------------------------------------- */

/* UART_1 = GPS. Each byte is fed into the line buffer; full lines are
 * picked up by the main loop via gps_uart_line_ready(). */
void UART_1_INST_IRQHandler(void)
{
    switch (DL_UART_Main_getPendingInterrupt(UART_1_INST)) {
    case DL_UART_MAIN_IIDX_RX: {
        uint8_t b = DL_UART_Main_receiveData(UART_1_INST);
        g_uart1_bytes_seen++;
        gps_uart_feed_byte(b);
        break;
    }
    default:
        break;
    }
}

/* UART_0 = debug. RX interrupt is enabled in SysConfig (so we can wake
 * from STANDBY on a host serial byte) but we don't actually consume the
 * data; just drain the FIFO so we don't take an unhandled IRQ. */
void UART_0_INST_IRQHandler(void)
{
    switch (DL_UART_Main_getPendingInterrupt(UART_0_INST)) {
    case DL_UART_MAIN_IIDX_RX:
        (void)DL_UART_Main_receiveData(UART_0_INST);
        break;
    default:
        break;
    }
}
