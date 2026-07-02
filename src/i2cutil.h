#ifndef I2C_UTIL_H
#define I2C_UTIL_H

#include "ti_msp_dl_config.h"
/* ── Timeout config ──────────────────────────────────────────────── */
#define I2C_TIMEOUT_TICKS   200   /* adjust to your worst-case clock-stretch budget */

/* Provide a 1 ms tick counter via SysTick / Timer interrupt, e.g.:
 *   volatile uint32_t g_ms_ticks = 0;
 *   void SysTick_Handler(void) { g_ms_ticks++; }
 */
extern volatile uint32_t g_rtc_tick_ctr;

/* ── Helpers ─────────────────────────────────────────────────────── */

/** Returns 1 if the given status bit(s) are SET before the deadline. */
static inline int wait_for_set(uint32_t status_mask, uint32_t deadline_ms)
{
    while (!(DL_I2C_getControllerStatus(I2C_INST) & status_mask)) {
		int32_t dt = g_rtc_tick_ctr - deadline_ms;
        if ((dt >= 0) && (dt <= 10)) //since the counter rolls over...
            return 0;   /* timed out */
    }
    return 1;
}

/** Returns 1 if the given status bit(s) are CLEAR before the deadline. */
static inline int wait_for_clear(uint32_t status_mask, uint32_t deadline_ms)
{
    while (DL_I2C_getControllerStatus(I2C_INST) & status_mask) {
        int32_t dt = g_rtc_tick_ctr - deadline_ms;
        if ((dt >= 0) && (dt <= 10)) //since the counter rolls over...
            return 0;   /* timed out */
    }
    return 1;
}

/* ── Public API ──────────────────────────────────────────────────── */

/**
 * write_i2c - Write `len` bytes from `buf` to the I2C device at ADDR.
 *
 * Returns:  0  on success
 *          -1  on NACK, timeout, or any bus error
 */
static int write_i2c(uint8_t addr, uint8_t *buf, size_t totalLen)
{
  uint32_t deadline = (g_rtc_tick_ctr + I2C_TIMEOUT_TICKS)&((1<<10)-1); //since ctr rolls over every 1024 ticks, we can do a cheap modulo like this
  int bytesSent = 0;
  /* 1. Wait for the controller to be idle */
    if (!wait_for_set(DL_I2C_CONTROLLER_STATUS_IDLE, deadline)){
        DL_I2C_flushControllerTXFIFO(I2C_INST);
        return -1;
    }

    // Fill initial up to 8 bytes (MSPM0 FIFO limit)
    bytesSent = DL_I2C_fillControllerTXFIFO(I2C_INST, buf, totalLen);

    // Tell the controller we intend to send 9 bytes total
    DL_I2C_startControllerTransfer(I2C_INST, addr, DL_I2C_CONTROLLER_DIRECTION_TX, totalLen);

    // Push the remaining byte(s) as the FIFO frees up during transmission
    while (bytesSent < totalLen) {
    if (!DL_I2C_isControllerTXFIFOFull(I2C_INST)) {
        bytesSent += DL_I2C_fillControllerTXFIFO(I2C_INST, &buf[bytesSent], totalLen - bytesSent);
    }
    int32_t dt = g_rtc_tick_ctr - deadline;
    if ((dt >= 0) && (dt <= 10)) {
        // recover the peripheral before bailing
        DL_I2C_flushControllerTXFIFO(I2C_INST);
        return -1;
    }
}

    /* 4. Wait until the bus is no longer busy */
    if (!wait_for_clear(DL_I2C_CONTROLLER_STATUS_BUSY_BUS, deadline)){
        DL_I2C_flushControllerTXFIFO(I2C_INST);
        return -1;
    }

    /* 5. Wait for idle (STOP has been sent) */
    if (!wait_for_set(DL_I2C_CONTROLLER_STATUS_IDLE, deadline)){
        DL_I2C_flushControllerTXFIFO(I2C_INST);
        return -1;
    }
      
    return 0;
}

/**
 * read_i2c - Read `len` bytes into `buf` from the I2C device at ADDR.
 *            Limited to 8 bytes (one RX FIFO depth).
 *
 * Returns:  number of bytes read  on success
 *          -1                     on NACK, timeout, or any bus error
 */
static int read_i2c(uint8_t addr, uint8_t *buf, size_t len)
{
	//can't read more than 8 bytes at a time
    uint32_t deadline = (g_rtc_tick_ctr + I2C_TIMEOUT_TICKS)&((1<<10)-1); //since ctr rolls over every 1024 ticks, we can do a cheap modulo like this

    /* 1. Wait for the controller to be idle */
    if (!wait_for_set(DL_I2C_CONTROLLER_STATUS_IDLE, deadline)){
        DL_I2C_flushControllerRXFIFO(I2C_INST);
        return -1;
    }

    /* 2. Start an RX transfer */
    DL_I2C_startControllerTransfer(I2C_INST, addr,
                                   DL_I2C_CONTROLLER_DIRECTION_RX, len);

    /* 3. Wait until the bus is no longer busy */
    if (!wait_for_clear(DL_I2C_CONTROLLER_STATUS_BUSY_BUS, deadline)){
        DL_I2C_flushControllerRXFIFO(I2C_INST);
        return -1;
    }

    /* 4. Wait for idle (STOP received / sent) */
    if (!wait_for_set(DL_I2C_CONTROLLER_STATUS_IDLE, deadline)){
        DL_I2C_flushControllerRXFIFO(I2C_INST);
        return -1;
    }
        

    /* 6. Drain the RX FIFO */
    for (size_t i = 0; i < len; i++)
        buf[i] = DL_I2C_receiveControllerData(I2C_INST);

    return (int)len;
}
#endif