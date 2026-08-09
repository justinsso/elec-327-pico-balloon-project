/*
 * gps_parse.c — see gps_parse.h for design notes.
 */

#include "gps_parse.h"
#include "minmea.h"

#include <math.h>
#include <string.h>

static gps_fix_t s_fix;

/* NaN for a float field that has never been populated. */
static float nan_f(void)
{
    /* NAN macro is in <math.h> for C99+. */
    return (float)NAN;
}

void gps_parse_reset(void)
{
    memset(&s_fix, 0, sizeof s_fix);
    s_fix.latitude_deg  = nan_f();
    s_fix.longitude_deg = nan_f();
    s_fix.altitude_m    = nan_f();
    s_fix.speed_knots   = nan_f();
    s_fix.valid         = false;
    s_fix.fix_quality   = 0;
    s_fix.satellites_tracked = 0;
}

gps_parse_result_t gps_process_line(const char *line)
{
    if (line == NULL || line[0] == '\0') {
        return GPS_PARSE_BAD;
    }

    enum minmea_sentence_id id = minmea_sentence_id(line, false);

    switch (id) {

    case MINMEA_SENTENCE_RMC: {
        struct minmea_sentence_rmc rmc;
        if (!minmea_parse_rmc(&rmc, line)) {
            s_fix.bad_count++;
            return GPS_PARSE_BAD;
        }
        s_fix.valid       = rmc.valid;
        s_fix.latitude_deg  = minmea_tocoord(&rmc.latitude);
        s_fix.longitude_deg = minmea_tocoord(&rmc.longitude);
        s_fix.speed_knots   = minmea_tofloat(&rmc.speed);
        s_fix.hours       = rmc.time.hours;
        s_fix.minutes     = rmc.time.minutes;
        s_fix.seconds     = rmc.time.seconds;
        if (rmc.date.year >= 0) {
            /* minmea returns 2-digit year; promote to 4-digit assuming
             * 2000-series (NMEA dates rolled over from 1999 to 2000). */
            s_fix.day   = rmc.date.day;
            s_fix.month = rmc.date.month;
            s_fix.year  = 2000 + rmc.date.year;
        }
        s_fix.rmc_count++;
        return GPS_PARSE_OK_RMC;
    }

    case MINMEA_SENTENCE_GGA: {
        struct minmea_sentence_gga gga;
        if (!minmea_parse_gga(&gga, line)) {
            s_fix.bad_count++;
            return GPS_PARSE_BAD;
        }
        s_fix.fix_quality        = gga.fix_quality;
        s_fix.satellites_tracked = gga.satellites_tracked;
        s_fix.altitude_m         = minmea_tofloat(&gga.altitude);
        /* GGA also has lat/lon and time-of-day; only overwrite if the
         * RMC channel hasn't given us anything yet, so we don't fight
         * the RMC for the time field on every cycle. */
        if (!s_fix.valid) {
            s_fix.latitude_deg  = minmea_tocoord(&gga.latitude);
            s_fix.longitude_deg = minmea_tocoord(&gga.longitude);
        }
        s_fix.hours   = gga.time.hours;
        s_fix.minutes = gga.time.minutes;
        s_fix.seconds = gga.time.seconds;
        s_fix.gga_count++;
        return GPS_PARSE_OK_GGA;
    }

    case MINMEA_INVALID:
        s_fix.bad_count++;
        return GPS_PARSE_BAD;

    default:
        /* Recognised but not interesting (GSA, GSV, VTG, ZDA, ...). */
        return GPS_PARSE_IGNORED;
    }
}

bool gps_get_fix(gps_fix_t *out)
{
    if (out == NULL) {
        return false;
    }
    *out = s_fix;
    return true;
}

void gps_grid_square(float lat, float lon, char *gridsquare){
    //following https://ham.stackexchange.com/questions/221/how-can-one-convert-from-lat-long-to-grid-square
    gridsquare[0]='A'+floor((lon+180)/20.0f);
    float lon_remainder = fmod((lon+180), 20);
    gridsquare[2]='0'+floor(lon_remainder/2);
    lon_remainder = fmod(lon_remainder, 2);
    gridsquare[4]='a'+floor(lon_remainder*12);

    gridsquare[1]='A'+floor((90+lat)/10);
    float lat_remainder = fmod((90+lat), 10);
    gridsquare[3]='0'+floor(lat_remainder);
    lat_remainder = fmod(lat_remainder, 1);
    gridsquare[5]='a'+floor(lat_remainder*24);
    gridsquare[6]=0; //null terminator
}
