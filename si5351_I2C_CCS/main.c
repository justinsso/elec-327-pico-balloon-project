<<<<<<< Updated upstream

#include "ti_msp_dl_config.h"
#include <stdio.h>
#include "si5351lib.h"
#include "wspr.h"

typedef struct{
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t d;
} pll_setting_t;

pll_setting_t freq_settings[2];

int main(void) {
    SYSCFG_DL_init();
    
    // Wait for power stabilization (~100ms at 32MHz)
    delay_cycles(3200000); 
    
    GPIOA->DOUTCLR31_0=1;
    GPIOA->DOUTSET31_0=1<<22;
    
    // Set test LED
    GPIOA->DOUTSET31_0=1<<9;
    delay_cycles(3200000);

    // Define two frequencies for FSK test. 
    // 14.078 MHz is the base, and we add an audible 100 Hz shift for testing.
    uint32_t freq0 = 14078000;
    uint32_t freq1 = 14078100; 

    // Variables to hold the PLL parameters for each tone
    uint32_t a0, b0, c0, d0;
    uint32_t a1, b1, c1, d1;

    // 1. Calculate the PLL settings for both frequencies beforehand.
    // This prevents the MCU from doing heavy math during transmission.
    si5351_calc_settings(freq0, &a0, &b0, &c0, &d0);
    si5351_calc_settings(freq1, &a1, &b1, &c1, &d1);

    // 2. Initialize the radio for the base frequency
    // This sets up the clocks and applies the divider (d0) permanently.
    radio_init(freq0);
    
    // 3. Turn on the RF output!
    start_output();

    // 4. Toggle frequencies in a loop
    while (1) {
        // Shift to frequency 1 (Tone 1)
        change_freq(a1, b1, c1);
        
        // Wait roughly 0.5 seconds (Assuming 32MHz system clock)
        delay_cycles(16000000); 

        // Shift back to frequency 0 (Tone 0)
        change_freq(a0, b0, c0);
        
        // Wait roughly 0.5 seconds
        delay_cycles(16000000); 
    }
=======

#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <string.h>
#include <stdio.h>

#include "ti_msp_dl_config.h"
#include <stdio.h>
#include "si5351lib.h"

typedef struct{
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t d;
} pll_setting_t;

pll_setting_t freq_settings[2];

/* ----------------------- UART0 debug print helpers ---------------------- */

/* Blocking single-byte transmit on UART_0 (debug backchannel). */
static void debug_putc(char c)
{
    while (DL_UART_Main_isTXFIFOFull(UART_0_INST)) {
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

int main(void) {
    SYSCFG_DL_init();
    
    // Wait for power stabilization (~100ms at 32MHz)
    delay_cycles(3200000); 
    GPIOA->DOUTCLR31_0=1;
    GPIOA->DOUTSET31_0=1<<22;
    delay_cycles(3200000);

    // Define two frequencies for FSK test. 
    // 14.078 MHz is the base, and we add an audible 100 Hz shift for testing.
    uint32_t freq0 = 14078000;
    uint32_t freq1 = 14078100; 

    // Variables to hold the PLL parameters for each tone
    uint32_t a0, b0, c0, d0;
    uint32_t a1, b1, c1, d1;

    // 1. Calculate the PLL settings for both frequencies beforehand.
    // This prevents the MCU from doing heavy math during transmission.
    si5351_calc_settings(freq0, &a0, &b0, &c0, &d0);
    si5351_calc_settings(freq1, &a1, &b1, &c1, &d1);

    // 2. Initialize the radio for the base frequency
    // This sets up the clocks and applies the divider (d0) permanently.
    radio_init(freq0);
    
    // 3. Turn on the RF output!
    start_output();

    // 4. Toggle frequencies in a loop
    while (1) {
        // Shift to frequency 1 (Tone 1)
        change_freq(a1, b1, c1);
        GPIOA->DOUTSET31_0 = 1<<9;
        
        // Wait roughly 0.5 seconds (Assuming 32MHz system clock)
        delay_cycles(16000000); 

        // Shift back to frequency 0 (Tone 0)
        change_freq(a0, b0, c0);
        GPIOA->DOUTCLR31_0 = 1<<9;
        
        // Wait roughly 0.5 seconds
        delay_cycles(16000000); 
    }
>>>>>>> Stashed changes
}