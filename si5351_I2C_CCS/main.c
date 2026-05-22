
#include "ti_msp_dl_config.h"
#include <stdio.h>
#include "stdbool.h"
#include "si5351lib.h"
#include "wspr.h"

// Preliminary states, initialize in header file later
typedef enum {
    SYS_INIT,
    SYS_WAIT,
    SYS_TX
} sys_state_t;

// Initialize State variables
volatile sys_state_t sys_state = SYS_INIT;
volatile bool send_i2c = false;
volatile bool tx_in_prog = false;

// PLL setting struct
typedef struct{
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t d;
} pll_setting_t;

// Initialize Frequency setting variables
pll_setting_t freq_settings[4];
uint8_t wspr_symbols[WSPR_SYMBOL_COUNT];
uint16_t current_symbol = 0;

// TIMG0 ISR
void TIMER_G0_INST_IRQHandler(void) {
    switch (DL_TimerG_getPendingInterrupt(TIMER_G0_INST)) {
        case DL_TIMER_IIDX_ZERO: // Or DL_TIMER_IIDX_LOAD depending on up/down count
            send_i2c = true;
            break;
        default:
            break;
    }
}


int main(void) {
    
    SYSCFG_DL_init();
    NVIC_EnableIRQ(TIMER_G0_INST_INT_IRQN);

    // Wait for power stabilization (~100ms at 32MHz)
    delay_cycles(3200000); 
    
    GPIOA->DOUTCLR31_0=1; //turn on TX PWR through TX_PWR_EN
    GPIOA->DOUTSET31_0=1<<22; //turn on SENS_VDD (BME280 needs to be powered to not pull down I2C lines)

    // Turn on debug LED
    // GPIOA->DOUTSET31_0=1<<9; 

    // 1. Generate WSPR Symbols 
    // "N0CALL" is a standard test callsign WSJT-X recognizes. 10dBm is arbitrary.
    wspr_encode("N0CALL", "EL29", 10, wspr_symbols);
        // Turn on debug LED
    GPIOA->DOUTSET31_0=1<<9; 

    // 2. Precalculate the 4 FSK Tone Settings
    uint32_t base_freq = 14078000; // base frequency = 14.078 MHz
    
    // !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
    // TODO: CHECK THIS! the calc_settings function only takes uint32_t?
    // Because your Si5351 library accepts integer frequencies, we round to nearest Hz.
    // !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
    uint32_t offsets[4] = {0, 1, 3, 4}; 

    for (int i = 0; i < 4; i++) {
        si5351_calc_settings(base_freq + offsets[i], 
                             &freq_settings[i].a, 
                             &freq_settings[i].b, 
                             &freq_settings[i].c, 
                             &freq_settings[i].d);
    }

    radio_init();
    sys_state = SYS_WAIT; // Initialization complete, enter wait state

    while (1) {
        if (sys_state == SYS_WAIT) {
            // Poll button (Active Low with Pull-Up)
            if ((DL_GPIO_readPins(GPIOA, DL_GPIO_PIN_6) & DL_GPIO_PIN_6) == 0) {
                // Crude debounce, just wait then check again (10 ms)
                delay_cycles(320000); 
                while((DL_GPIO_readPins(GPIOA, DL_GPIO_PIN_6) & DL_GPIO_PIN_6) == 0);
                
                // Transition to Transmit State
                sys_state = SYS_TX;
                tx_in_prog = true;
                current_symbol = 0;
                
                start_output();
                
                // Transmit the first symbol immediately
                uint8_t sym = wspr_symbols[0];
                change_freq(freq_settings[sym].a, freq_settings[sym].b, 
                            freq_settings[sym].c, freq_settings[sym].d);
                current_symbol++;
                
                // Start the Timer for subsequent symbols
                DL_TimerG_startCounter(TIMER_G0_INST);
            } else {
                __WFI(); // Sleep if nothing is happening
            }
        } 
        else if (sys_state == SYS_TX) {
            // Woken up by an interrupt. Check if it was our Timer.
            if (send_i2c) {
                send_i2c = false;
                
                if (current_symbol < WSPR_SYMBOL_COUNT) {
                    uint8_t sym = wspr_symbols[current_symbol];
                    change_freq(freq_settings[sym].a, freq_settings[sym].b, 
                                freq_settings[sym].c, freq_settings[sym].d);
                    current_symbol++;
                } else {
                    // All symbols transmitted
                    tx_in_prog = false;
                    DL_TimerG_stopCounter(TIMER_G0_INST);
                    stop(); // Turn off RF
                    sys_state = SYS_WAIT; // Return to waiting for next button press
                }
            }
            __WFI(); // Go to sleep until the next timer tick
        }
    }
}