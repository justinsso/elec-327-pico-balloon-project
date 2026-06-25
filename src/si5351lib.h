#ifndef SI5351LIB_H
#define SI5351LIB_H

#include <stdint.h>
#include <stdbool.h>


// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
// ADD Si5351 DATASHEET HERE - GITHUB LINK
// !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!


// -----------------------------------------------------------------------------
// Data Structures & Enums
// -----------------------------------------------------------------------------

typedef struct {
  uint32_t a;
  uint32_t b;
  uint32_t c;
  uint32_t d;
} pll_setting_t;

enum PLL_SELECT {
    PLL_A,
    PLL_B
};
//add pll assignment array perhaps

enum CLK_SRC {
  SRC_XTAL,
  SRC_CLKIN,
  SRC_RSVD,
  SRC_MS
};

enum clk_drive_strength {
  DRV_2MA,
  DRV_4MA,
  DRV_6MA,
  DRV_8MA
};

//set XTAL_CL[1:0]
enum LOAD_SELECT {
    LOAD_NONE, //do not use
    LOAD_6PF,
    LOAD_8PF,
    LOAD_10PF
};

enum R_DIV {
    DIV_1,
    DIV_2,
    DIV_4,
    DIV_8,
    DIV_16,
    DIV_32,
    DIV_64,
    DIV_128
};

// Farey sequence-based rational approximation of numbers.
// Per Magnusson, 2024, 2025
// MIT licence, http://www.opensource.org/licenses/mit-license.php
// Type to represent (positive) rational numbers
typedef struct {
    uint32_t numerator;
    uint32_t denominator;
    uint32_t iterations;   // Just for debugging
} rational_t;

// -----------------------------------------------------------------------------
// Low-Level I2C & Register Functions
// -----------------------------------------------------------------------------

//notes on registers:
//registers are 8 bits each, but a value can be split up among a few registers
//sometimes the register layout is really confusing :/

void si5351_write_reg(uint8_t reg, uint8_t data);
uint8_t si5351_read_reg(uint8_t reg);

//standard format like [7:0]
//if skipread is 0, it will overwrite the rest of the register with 0
//[b:a] write from bit b to bit a
void si5351_write_sub_reg(uint8_t reg, uint8_t data, uint8_t b, uint8_t a, bool skipread);

//standard format like [7:0]
//[b:a] read from bit b to bit a
uint32_t si5351_read_sub_reg(uint8_t reg, uint8_t b, uint8_t a);


// -----------------------------------------------------------------------------
// Core Si5351 Configuration Functions
// -----------------------------------------------------------------------------


void si5351_set_output(uint8_t output_pin, bool enabled, bool int_mode, enum PLL_SELECT ms_src, bool inv, enum CLK_SRC clk_src, enum clk_drive_strength drive);

//atomically enable/disable si5351 outputs (1 means enable, 0 means disable)
void si5351_mask_enable(uint8_t mask);

//toggle all ouputs per etherkit's si5351 library
void si5351_reset(void);

// Set load capacitor (required for correct functioning, default 10 pF)
void si5351_set_xtal_load(enum LOAD_SELECT load);

// PLL reset must be performed when resetting overall
void si5351_reset_pll(enum PLL_SELECT pll);

//si5351_init() - turns on PLLs and sets frequency 
// sets PLL, multisynth divider, and outputs, but does not actually output any signals
// we're doing complementary outputs, there's a way to do this using the INV bit
void si5351_init(void);

//low level PLL setting
//takes in a, b, and c and configures registers for PLL multiplication stage
void si5351_set_pll(enum PLL_SELECT pll, uint32_t a, uint32_t b, uint32_t c);

void si5351_set_div(uint8_t msynth_num, uint32_t a, uint32_t b, uint32_t c);

void si5351_set_r_div(uint8_t msynth_num, enum R_DIV div);

void si5351_set_phase_offset(uint8_t msynth_num, uint8_t quarter_periods);

//for 150-200MHz generation, need to:
//MSx_P1=0; MSx_P2=0; MSx_p3=1; MSx_INT=1; MSx_DIVBY4[1:0]=0b11;
void si5351_set_vhf_mode(uint8_t msynth_num, bool vhf_mode);

//set reference frequency in MHz
void si5351_set_reference(uint32_t freq);


// -----------------------------------------------------------------------------
// Math & High-Level Frequency Calculation
// -----------------------------------------------------------------------------

//higher level stuff like direct frequency setting

rational_t rational_approximation(double target, uint32_t maxdenom);

//calculate multisynth divider
double si5351_calc_settings(double freq, uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d);

uint32_t si5351_set_freq_quadrature(uint32_t freq);


// -----------------------------------------------------------------------------
// Radio Application Functions (WSPR/JS8)
// -----------------------------------------------------------------------------

//4 functions for si5351 WSPR and JS8

void radio_init();

// start output - enable output (now output signal)
void radio_start_output(void);

// change frequency
void radio_change_freq(uint32_t new_a, uint32_t new_b, uint32_t new_c, uint32_t new_d);

// stops transmission 
void radio_stop_output(void);

#endif // SI5351LIB_H