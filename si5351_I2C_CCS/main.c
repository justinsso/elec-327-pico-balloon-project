

#include "ti_msp_dl_config.h"
#include <stdio.h>
#include "si5351lib.h"

// 1. Luke's original main.c code
/*
#define SCL 17
#define SDA 16
#define FREQ 26988900 

uint32_t freq_list[] = {
    7175000,
    7175003,
    7175006,
    7175050,
    7175001,
    7200000,
    14150000,
    14300000,
    53000000
};

//actual frequency is 26.9985MHz
int main() {
// TODO: change below, a lot of this will be done in sysconfig instead

    stdio_init_all(); //enable usb for ease of reprogramming
    sleep_ms(1000);
    i2c_init(i2c0, 400000);
    gpio_set_function(SCL, GPIO_FUNC_I2C);
    gpio_set_function(SDA, GPIO_FUNC_I2C);
    gpio_pull_up(SDA);
    gpio_pull_up(SCL);
    gpio_init(25);
    gpio_set_dir(25, GPIO_OUT);

    //si5351 init
    si5351_set_reference(FREQ);
    si5351_set_xtal_load(LOAD_10PF);
    si5351_init();
    // si5351_set_div(0, 60, 0, (1<<20));
    // si5351_set_div(1, 60, 0, (1<<20));
    // si5351_set_phase_offset(1, 60);
    // si5351_reset_pll(PLL_A);
    // si5351_set_pll(PLL_A, 27, 0, (1<<20));
    si5351_set_freq_quadrature(13560000);
    sleep_ms(2000);
    //calculate frequencies
    while (true) {
        tight_loop_contents();
    }
}
*/

// 2. Code to write/read 0x80 from Reg 16
/*
        // Global variable to check the value written to register and read back
        volatile uint8_t readback_val = 0;

        int main(void) {
            // 1. Initialize the MSPM0 hardware (Clocks, GPIO, I2C via SysConfig)
            SYSCFG_DL_init();

            // 2. Wait a fraction of a second to ensure the Si5351 is fully powered up
            // (Assuming default 32MHz CPU clock, this is roughly 100ms)
            delay_cycles(3200000); 

            // 3. THE TEST
            si5351_write_reg(16, 0x80);

            readback_val = si5351_read_reg(16);
            // 4. THE FINISH LINE
            while (1) {
                // If the code reaches here, the test passed!
                __WFE(); // Wait for event (low power sleep)
            }
        }
*/

int main(void) {
    SYSCFG_DL_init();
    
    // Wait briefly for power stabilization
    delay_cycles(3200000); 
    GPIOA->DOUT31_0=~0x1;

    // 1. Initialize the radio for 20 meters (14.078 MHz)
    radio_init(14078000);
    
    // 2. Turn on the RF output!
    start_output();

    while (1) {
        // The MSPM0 can go to sleep now. 
        // The Si5351 is continuously generating 14.078 MHz on its own!
    }
}