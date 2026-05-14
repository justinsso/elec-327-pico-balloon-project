/*
 * test_gps_pc.c
 *
 * Host-PC unit test for gps_uart.c + gps_parse.c + minmea.c.
 *
 * Feeds canonical NMEA sentences byte-by-byte into the line-buffer
 * (just like the UART RX ISR will on the MSPM0) and verifies that the
 * parser populates the fix struct as expected. No MCU, no LaunchPad
 * required - runs anywhere with a C99 compiler and libc.
 *
 * Build:  cd pc_test && make
 * Run:    ./test_gps_pc
 */

#include "../uart_echo_interrupts_standby/gps_uart.h"
#include "../uart_echo_interrupts_standby/gps_parse.h"

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ----------------------------- test harness ----------------------------- */

static int g_failures = 0;
static int g_checks   = 0;
static const char *g_current_test = "";

#define CHECK(cond) do {                                                   \
    g_checks++;                                                            \
    if (!(cond)) {                                                         \
        g_failures++;                                                      \
        fprintf(stderr,                                                    \
            "  FAIL [%s] %s:%d: %s\n",                                     \
            g_current_test, __FILE__, __LINE__, #cond);                    \
    }                                                                      \
} while (0)

#define CHECK_NEAR(a, b, eps) do {                                         \
    g_checks++;                                                            \
    double _aa = (double)(a), _bb = (double)(b);                           \
    if (!(fabs(_aa - _bb) < (eps))) {                                      \
        g_failures++;                                                      \
        fprintf(stderr,                                                    \
            "  FAIL [%s] %s:%d: |%g - %g| < %g\n",                         \
            g_current_test, __FILE__, __LINE__, _aa, _bb, (double)(eps));  \
    }                                                                      \
} while (0)

#define BEGIN_TEST(name) do { g_current_test = name; printf("[run ] %s\n", name); } while (0)
#define END_TEST()       do { printf("[done] %s\n", g_current_test); } while (0)

/* ------------------------- input simulation ----------------------------- */

static void feed_sentence(const char *s)
{
    while (*s) {
        gps_uart_feed_byte((uint8_t)*s++);
    }
    gps_uart_feed_byte((uint8_t)'\r');
    gps_uart_feed_byte((uint8_t)'\n');
}

static gps_parse_result_t drain_one(void)
{
    char line[GPS_UART_LINE_MAX];
    CHECK(gps_uart_line_ready());
    size_t n = gps_uart_take_line(line, sizeof line);
    CHECK(n > 0);
    return gps_process_line(line);
}

/* --------------------------------- tests -------------------------------- */

/* Canonical $GPRMC / $GPGGA examples with the well-known checksums. */
static const char *RMC_SENTENCE =
    "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A";

static const char *GGA_SENTENCE =
    "$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47";

/* VTG with computed *21 checksum for this exact body. */
static const char *VTG_SENTENCE =
    "$GPVTG,084.4,T,,,022.4,N,041.5,K*21";

/* GN-prefixed RMC, computed checksum *74. Verifies multi-GNSS talker. */
static const char *RMC_SENTENCE_GN =
    "$GNRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*74";

static void test_rmc_parses(void)
{
    BEGIN_TEST("RMC parses lat/lon/time/date");
    gps_uart_reset();
    gps_parse_reset();

    feed_sentence(RMC_SENTENCE);
    gps_parse_result_t r = drain_one();
    CHECK(r == GPS_PARSE_OK_RMC);

    gps_fix_t fix;
    CHECK(gps_get_fix(&fix));
    CHECK(fix.valid == true);
    CHECK(fix.rmc_count == 1);
    CHECK(fix.bad_count == 0);

    CHECK_NEAR(fix.latitude_deg,  48.1173, 0.001);
    CHECK_NEAR(fix.longitude_deg, 11.5167, 0.001);
    CHECK_NEAR(fix.speed_knots,   22.4,    0.01);

    CHECK(fix.hours   == 12);
    CHECK(fix.minutes == 35);
    CHECK(fix.seconds == 19);
    CHECK(fix.day     == 23);
    CHECK(fix.month   == 3);

    CHECK(gps_uart_overflow_count() == 0);
    END_TEST();
}

static void test_gga_parses(void)
{
    BEGIN_TEST("GGA parses altitude/sat_count/fix_quality");
    gps_uart_reset();
    gps_parse_reset();

    feed_sentence(GGA_SENTENCE);
    gps_parse_result_t r = drain_one();
    CHECK(r == GPS_PARSE_OK_GGA);

    gps_fix_t fix;
    CHECK(gps_get_fix(&fix));
    CHECK(fix.fix_quality        == 1);
    CHECK(fix.satellites_tracked == 8);
    CHECK_NEAR(fix.altitude_m, 545.4, 0.1);
    CHECK(fix.gga_count == 1);
    END_TEST();
}

static void test_vtg_ignored(void)
{
    BEGIN_TEST("VTG is silently ignored");
    gps_uart_reset();
    gps_parse_reset();

    feed_sentence(VTG_SENTENCE);
    gps_parse_result_t r = drain_one();
    CHECK(r == GPS_PARSE_IGNORED);

    gps_fix_t fix;
    CHECK(gps_get_fix(&fix));
    CHECK(fix.rmc_count == 0);
    CHECK(fix.gga_count == 0);
    CHECK(fix.bad_count == 0);
    END_TEST();
}

static void test_lf_only_terminator(void)
{
    BEGIN_TEST("Bare LF (no CR) still terminates a line");
    gps_uart_reset();
    gps_parse_reset();

    const char *s = RMC_SENTENCE;
    while (*s) gps_uart_feed_byte((uint8_t)*s++);
    gps_uart_feed_byte((uint8_t)'\n');

    CHECK(gps_uart_line_ready());
    gps_parse_result_t r = drain_one();
    CHECK(r == GPS_PARSE_OK_RMC);
    END_TEST();
}

static void test_back_to_back(void)
{
    BEGIN_TEST("Back-to-back RMC + GGA both arrive");
    gps_uart_reset();
    gps_parse_reset();

    feed_sentence(RMC_SENTENCE);
    gps_parse_result_t r1 = drain_one();
    CHECK(r1 == GPS_PARSE_OK_RMC);

    feed_sentence(GGA_SENTENCE);
    gps_parse_result_t r2 = drain_one();
    CHECK(r2 == GPS_PARSE_OK_GGA);

    gps_fix_t fix;
    CHECK(gps_get_fix(&fix));
    CHECK(fix.rmc_count == 1);
    CHECK(fix.gga_count == 1);
    CHECK_NEAR(fix.latitude_deg,  48.1173, 0.001);
    CHECK_NEAR(fix.altitude_m,    545.4,   0.1);
    END_TEST();
}

static void test_overflow_when_consumer_lazy(void)
{
    BEGIN_TEST("Second line dropped if first not drained");
    gps_uart_reset();
    gps_parse_reset();

    feed_sentence(RMC_SENTENCE);
    feed_sentence(GGA_SENTENCE);

    CHECK(gps_uart_overflow_count() == 1);
    gps_parse_result_t r = drain_one();
    CHECK(r == GPS_PARSE_OK_RMC);
    CHECK(!gps_uart_line_ready());
    END_TEST();
}

static void test_overflow_long_line(void)
{
    BEGIN_TEST("A line longer than the buffer is dropped, not corrupted");
    gps_uart_reset();
    gps_parse_reset();

    for (size_t i = 0; i < (GPS_UART_LINE_MAX + 50); i++) {
        gps_uart_feed_byte((uint8_t)'X');
    }
    gps_uart_feed_byte((uint8_t)'\n');

    CHECK(!gps_uart_line_ready());
    CHECK(gps_uart_overflow_count() >= 1);

    feed_sentence(RMC_SENTENCE);
    gps_parse_result_t r = drain_one();
    CHECK(r == GPS_PARSE_OK_RMC);
    END_TEST();
}

static void test_gn_talker_accepted(void)
{
    BEGIN_TEST("GN-prefixed RMC is accepted (multi-GNSS modules)");
    gps_uart_reset();
    gps_parse_reset();

    feed_sentence(RMC_SENTENCE_GN);
    gps_parse_result_t r = drain_one();
    CHECK(r == GPS_PARSE_OK_RMC);

    gps_fix_t fix;
    gps_get_fix(&fix);
    CHECK_NEAR(fix.latitude_deg, 48.1173, 0.001);
    END_TEST();
}

static void test_garbage_then_good(void)
{
    BEGIN_TEST("Bad checksum is reported, then a good line still parses");
    gps_uart_reset();
    gps_parse_reset();

    const char *bad =
        "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*00";
    feed_sentence(bad);
    gps_parse_result_t r1 = drain_one();
    CHECK(r1 == GPS_PARSE_BAD);

    feed_sentence(RMC_SENTENCE);
    gps_parse_result_t r2 = drain_one();
    CHECK(r2 == GPS_PARSE_OK_RMC);

    gps_fix_t fix;
    gps_get_fix(&fix);
    CHECK(fix.bad_count == 1);
    CHECK(fix.rmc_count == 1);
    END_TEST();
}

/* --------------------------------- main --------------------------------- */

int main(void)
{
    test_rmc_parses();
    test_gga_parses();
    test_vtg_ignored();
    test_lf_only_terminator();
    test_back_to_back();
    test_overflow_when_consumer_lazy();
    test_overflow_long_line();
    test_gn_talker_accepted();
    test_garbage_then_good();

    printf("\n");
    if (g_failures == 0) {
        printf("ALL %d CHECKS PASSED\n", g_checks);
        return 0;
    }
    printf("FAILED: %d / %d checks\n", g_failures, g_checks);
    return 1;
}
