#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include <stdio.h>
#include "si5351lib.cpp"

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
