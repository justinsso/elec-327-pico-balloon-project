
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
    
    GPIOA->DOUTCLR31_0=1; //turn on TX PWR through TX_PWR_EN
    GPIOA->DOUTSET31_0=1<<22; //turn on SENS_VDD (BME280 needs to be powered to not pull down I2C lines)
    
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
    radio_init();
    
    // 3. Turn on the RF output!
    start_output();

    // 4. Toggle frequencies in a loop
    while (1) {
        // Shift to frequency 1 (Tone 1)
        change_freq(a1, b1, c1, d1);
        GPIOA->DOUTSET31_0=1<<9;
        
        // Wait roughly 0.5 seconds (Assuming 32MHz system clock)
        delay_cycles(16000000); 

        // Shift back to frequency 0 (Tone 0)
        change_freq(a0, b0, c0, d0);
        GPIOA->DOUTCLR31_0=1<<9;
        
        // Wait roughly 0.5 seconds
        delay_cycles(16000000); 
    }
}