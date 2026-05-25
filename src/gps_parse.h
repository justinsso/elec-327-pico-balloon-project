/*
 * gps_parse.h
 *
 * Thin wrapper over minmea that turns a NUL-terminated NMEA sentence
 * into our project's gps_fix_t struct. Pure C, no MCU dependencies.
 *
 * Usage:
 *
 *   char line[GPS_UART_LINE_MAX];
 *   if (gps_uart_take_line(line, sizeof line) > 0) {
 *       gps_process_line(line);
 *   }
 *
 *   gps_fix_t fix;
 *   if (gps_get_fix(&fix) && fix.valid) { ... }
 *
 * The fix struct is updated in place: RMC sentences contribute
 * lat/lon/time/date/speed/valid, GGA contributes altitude/fix_quality/
 * sat_count. Anything unrecognised is silently ignored.
 */

#ifndef GPS_PARSE_H
#define GPS_PARSE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    GPS_PARSE_OK_RMC,    /* successfully parsed an RMC sentence */
    GPS_PARSE_OK_GGA,    /* successfully parsed a GGA sentence */
    GPS_PARSE_IGNORED,   /* recognised but uninteresting (e.g. GSV, VTG) */
    GPS_PARSE_BAD,       /* failed checksum or malformed */
} gps_parse_result_t;

typedef struct {
    /* Latest position, in degrees. NaN if never set. */
    float    latitude_deg;
    float    longitude_deg;
    /* Altitude in metres above MSL, from GGA. NaN if never set. */
    float    altitude_m;
    /* Speed over ground in knots, from RMC. NaN if never set. */
    float    speed_knots;

    /* RMC validity flag ('A' status). */
    bool     valid;
    /* GGA fix quality: 0=invalid, 1=GPS fix, 2=DGPS fix, etc. */
    int      fix_quality;
    int      satellites_tracked;

    /* UTC time-of-day from the last RMC or GGA. */
    int      hours;
    int      minutes;
    int      seconds;

    /* Date from the last RMC. */
    int      day;
    int      month;
    int      year;        /* 4-digit year, e.g. 2026 */

    /* Counters since boot for diagnostics. */
    uint32_t rmc_count;
    uint32_t gga_count;
    uint32_t bad_count;
} gps_fix_t;

/* Reset internal fix state to "no fix". */
void gps_parse_reset(void);

/* Feed one complete NMEA sentence (NUL-terminated, no trailing CR/LF).
 * Returns the kind of result so the caller can log appropriately. */
gps_parse_result_t gps_process_line(const char *line);

/* Copy a snapshot of the latest fix into *out. Returns true if a copy
 * was made (always true for a non-NULL out). */
bool gps_get_fix(gps_fix_t *out);

//takes in latitude and longitude and returns a 6 character grid square string
void gps_grid_square(float lat, float lon, char *gridsquare);

#ifdef __cplusplus
}
#endif

#endif /* GPS_PARSE_H */
