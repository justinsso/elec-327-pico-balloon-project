#ifndef DEBUG_H
#define DEBUG_H

#include "config.h"
#include <stdint.h>
#include <stdbool.h>
#include "printf.h"
#include "queue.h"

#include "ti_msp_dl_config.h"
#include <ti/devices/msp/msp.h>
#include <ti/driverlib/driverlib.h>
#include <ti/driverlib/m0p/dl_core.h>

void printstring(const char *s);
//debug mode switch
#ifdef PRINT_DEBUG
    #define debug_printf(...) printf(__VA_ARGS__)
    #define debug_puts(s) printstring(s)
#else
    #define debug_printf(...) ((void)0)
    #define debug_puts(s) ((void)0)
#endif

enum led_mode {
    LED_BLINK_SLOW,
    LED_BLINK_FAST,
    LED_PULSE_FAST,
    LED_PULSE_SLOW,
    LED_OFF,
    LED_ON,
};

typedef struct {
    enum led_mode mode;
    uint16_t on_time;
    uint16_t off_time;
    uint16_t counter;
    uint8_t position;
} led_state_t;

typedef struct {
    uint16_t on_time;
    uint16_t off_time;
} led_time_t;

bool debug_queue_not_empty(void);
void debug_init(void);

void debug_led_mode(led_state_t *led_state, enum led_mode new_mode);
void debug_led_update(led_state_t *led_state);


#endif
