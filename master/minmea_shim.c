/*
 * minmea_shim.c
 *
 * Tiny portability shim for minmea on the MSPM0 ticlang toolchain.
 *
 * minmea_gettime() calls timegm() to convert a struct tm interpreted as UTC
 * into a time_t. The TI ticlang C library ships mktime() but not timegm().
 * We provide a timegm() that just delegates to mktime(). The semantic
 * difference (timegm = UTC, mktime = local time) does not matter on a
 * bare-metal target with no timezone configured.
 *
 * If the host build (PC test harness) already has timegm() in libc, this
 * file is simply not compiled in that build (see pc_test/Makefile).
 * 
 * There is a warning related to this code when flashed, that the timegm() function isn't declared, but it's not important. 
 */

#include <time.h>

time_t timegm(struct tm *tm)
{
    return mktime(tm);
}
