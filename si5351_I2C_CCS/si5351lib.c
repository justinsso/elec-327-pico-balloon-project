#include "ti_msp_dl_config.h"
#include "si5351lib.h"
#include <stdio.h>
#include <stdint.h>
#include <math.h>
#include <stdbool.h>

#define ADDR 0x60
// !!!!!!!!!!!!!! CHECK IF NECESSARY
#define TX_OUTPUT_PIN_1 0 // Used for WSPR/JS8 radio functions
#define TX_OUTPUT_PIN_2 1
//actually using two pins driven inverse from each other
//iirc there's an INV bit and/or a way to connect to the MS divider for another pin. Check AN619 for more info

// -----------------------------------------------------------------------------
// Low-Level I2C & Register Functions
// -----------------------------------------------------------------------------

void si5351_write_reg(uint8_t reg, uint8_t data){
    uint8_t dat_out[2] = {reg, data};
    
    // 1. Wait until I2C is idle
    while (!(DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_IDLE));
    
    // 2. Fill the FIFO with 2 bytes
    DL_I2C_fillControllerTXFIFO(I2C_INST, dat_out, 2);
    
    // 3. Start the transfer
    DL_I2C_startControllerTransfer(I2C_INST, ADDR, DL_I2C_CONTROLLER_DIRECTION_TX, 2);
    
    // 4. Wait for the bus to become free by blocking
    while (DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_BUSY_BUS);
    while (!(DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_IDLE));
}

uint8_t si5351_read_reg(uint8_t reg){
    uint8_t dat_out = 0;
    
    // Old Pico Code:
    // i2c_write_blocking(i2c0, ADDR, &reg, 1, false);
    // i2c_read_blocking(i2c0, ADDR, &dat_out, 1, false);
        
    // TODO: Replace with TI Driverlib I2C Write/Read sequence:
 
    // --- STEP 1: Write the register address ---
    while (!(DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_IDLE));
    DL_I2C_fillControllerTXFIFO(I2C_INST, &reg, 1);
    DL_I2C_startControllerTransfer(I2C_INST, ADDR, DL_I2C_CONTROLLER_DIRECTION_TX, 1);
    while (DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_BUSY_BUS);
    
    // --- STEP 2: Read the data back ---
    while (!(DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_IDLE));
    DL_I2C_startControllerTransfer(I2C_INST, ADDR, DL_I2C_CONTROLLER_DIRECTION_RX, 1);
    while (DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_BUSY_BUS);
    while (!(DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_IDLE));
    
    // Grab the byte from the RX FIFO
    dat_out = DL_I2C_receiveControllerData(I2C_INST);
    
    return dat_out;
  }

void si5351_write_sub_reg(uint8_t reg, uint8_t data, uint8_t b, uint8_t a, bool skipread){ 
    uint8_t bitlen = b-a+1;
    uint8_t maskleninv = 8-(bitlen);
    uint8_t mask = (uint8_t)(0xFF<<(maskleninv))>>(maskleninv);
    
    data = data & mask; //make sure data is correct bitwidth
    mask = mask << a;   //shift mask to position in byte
    data = (data << a); //shift data to position in byte
    
    if (skipread){
        si5351_write_reg(reg, data);
    } else{
        uint8_t prev_val = si5351_read_reg(reg);
        //mask out with zeroes in insertion position
        uint8_t new_val;
        new_val = prev_val & ~mask;
        new_val |= data;
        si5351_write_reg(reg, new_val);
    }
}

uint32_t si5351_read_sub_reg(uint8_t reg, uint8_t b, uint8_t a){ 
    uint8_t bitlen = b-a+1;
    uint8_t maskleninv = 8-(bitlen);
    uint8_t mask = (uint8_t)(0xFF<<(maskleninv))>>(maskleninv);
    mask = mask << a;
    uint8_t read = si5351_read_reg(reg);
    return read & mask;
}


// -----------------------------------------------------------------------------
// Core Si5351 Configuration Functions
// -----------------------------------------------------------------------------

void si5351_set_output(uint8_t output_pin, bool enabled, bool int_mode, enum PLL_SELECT ms_src, bool inv, enum CLK_SRC clk_src, enum clk_drive_strength drive){
  if (output_pin>7) return;
  uint8_t pdn_val = enabled?0:1;
  uint8_t intmode_val = int_mode?1:0;
  uint8_t inv_val = inv?1:0;
  uint8_t regval = (pdn_val<<7)|(intmode_val<<6)|(ms_src<<5)|(inv_val<<4)|(clk_src<<2)|(drive);
  si5351_write_reg(16+output_pin, regval);
}

//atomically enable/disable si5351 outputs (1 means enable, 0 means disable)
void si5351_mask_enable(uint8_t mask){
  si5351_write_reg(3, ~mask);
}

//toggle all outputs (I'm not sure if this is necessary, but it's used in etherkit's si5351 code (and presumaby the Linux driver))
void si5351_reset(){
    for (int i=0; i<7; i++){
        si5351_set_output(i, false, false, PLL_A, false, SRC_MS, DRV_8MA);
    }
    for (int i=0; i<7; i++){
        si5351_set_output(i, true, false, PLL_A, false, SRC_MS, DRV_8MA);
    }
}

void si5351_set_xtal_load(enum LOAD_SELECT load){
    si5351_write_reg(183, (load<<6)|0b00010010);
}

void si5351_reset_pll(enum PLL_SELECT pll){
    if (pll==PLL_A){
        si5351_write_reg(177, (1<<5));
    } else if (pll==PLL_B){
        si5351_write_reg(177, (1<<7));
    }
}

void si5351_init(){
    //set CLKIN_DIV to 1
    //set PLLA_SRC to 0 (XTAL)
    //set PLLB_SRC to 0 (XTAL)
    si5351_write_sub_reg(15, 0b00, 7, 6, false);
    si5351_write_sub_reg(15, 0b00, 3, 2, false);
    si5351_reset();

    //disable spread spectrum
    si5351_write_sub_reg(149, 0b0, 7, 7, false);
    
    si5351_reset_pll(PLL_A);
    si5351_reset_pll(PLL_B);
}

void si5351_set_pll(enum PLL_SELECT pll, uint32_t a, uint32_t b, uint32_t c){
     //MSNx_P1[17:0] = 128*a+((128*b)/c)-512;
    //MSNx_P2[19:0] = 128*b-c*((128*b)/c); //this is directly from AN619. It says to floor the 128*b/c before multiplying by c
    //MSNx_P3[19:0] = c
    uint32_t P1 = 128 * a + ((128 * b) / c) - 512;
    uint32_t P2 = 128 * b - c * ((128 * b) / c);
    uint32_t P3 = c;
    
    //based on etherkit si5351
    uint8_t databuf[9];
    uint8_t i = 0;
    uint8_t temp;

    databuf[i++] = (uint8_t)(26+(pll*8)); //starting register

    temp = ((P3 >> 8) & 0xFF);
    databuf[i++] = temp;

    temp = (uint8_t)(P3  & 0xFF);
    databuf[i++] = temp;

    // Register 28
    temp = (uint8_t)((P1 >> 16) & 0x03);
    databuf[i++] = temp;

    // Registers 29-30
    temp = (uint8_t)((P1 >> 8) & 0xFF);
    databuf[i++] = temp;

    temp = (uint8_t)(P1  & 0xFF);
    databuf[i++] = temp;

    // Register 31
    temp = (uint8_t)((P3 >> 12) & 0xF0);
    temp += (uint8_t)((P2 >> 16) & 0x0F);
    databuf[i++] = temp;

    // Registers 32-33
    temp = (uint8_t)((P2 >> 8) & 0xFF);
    databuf[i++] = temp;

    temp = (uint8_t)(P2  & 0xFF);
    databuf[i++] = temp;

    // polling block for 9 bytes
    uint32_t bytesSent = 0;
    uint16_t totalLen = 9;

    while (!(DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_IDLE));

    // Fill initial up to 8 bytes (MSPM0 FIFO limit)
    bytesSent = DL_I2C_fillControllerTXFIFO(I2C_INST, databuf, totalLen);

    // Tell the controller we intend to send 9 bytes total
    DL_I2C_startControllerTransfer(I2C_INST, ADDR, DL_I2C_CONTROLLER_DIRECTION_TX, totalLen);

    // Push the remaining byte(s) as the FIFO frees up during transmission
    while (bytesSent < totalLen) {
        if (!DL_I2C_isControllerTXFIFOFull(I2C_INST)) {
            bytesSent += DL_I2C_fillControllerTXFIFO(I2C_INST, &databuf[bytesSent], totalLen - bytesSent);
        }
    }

    // Wait for completion
    while (DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_BUSY_BUS);
    while (!(DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_IDLE));
    
}

void si5351_set_div(uint8_t msynth_num, uint32_t a, uint32_t b, uint32_t c){ 
    //MSNx_P1[17:0] = 128*a+((128*b)/c)-512;
    //MSNx_P2[19:0] = 128*b-c*((128*b)/c); //this is directly from AN619. It says to floor the 128*b/c before multiplying by c
    //MSNx_P3[19:0] = c
    uint32_t P1 = 128 * a + ((128 * b) / c) - 512;
    uint32_t P2 = 128 * b - c * ((128 * b) / c);
    uint32_t P3 = c;
    //based on etherkit si5351
    uint8_t databuf[9];
    uint8_t i = 0;
    uint8_t temp;

    databuf[i++] = (uint8_t)(42+(msynth_num*8)); //starting register

    temp = ((P3 >> 8) & 0xFF);
    databuf[i++] = temp;

    temp = (uint8_t)(P3  & 0xFF);
    databuf[i++] = temp;

    // Register 28
    temp = (uint8_t)((P1 >> 16) & 0x03);
    databuf[i++] = temp;

    // Registers 29-30
    temp = (uint8_t)((P1 >> 8) & 0xFF);
    databuf[i++] = temp;

    temp = (uint8_t)(P1  & 0xFF);
    databuf[i++] = temp;

    // Register 31
    temp = (uint8_t)((P3 >> 12) & 0xF0);
    temp += (uint8_t)((P2 >> 16) & 0x0F);
    databuf[i++] = temp;

    // Registers 32-33
    temp = (uint8_t)((P2 >> 8) & 0xFF);
    databuf[i++] = temp;

    temp = (uint8_t)(P2  & 0xFF);
    databuf[i++] = temp;
    
    // Old Pico Code: i2c_write_blocking(i2c0, ADDR, databuf, 9, false);
    
    // polling block for 9 bytes
    uint32_t bytesSent = 0;
    uint16_t totalLen = 9;

    while (!(DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_IDLE));

    // Fill initial up to 8 bytes (MSPM0 FIFO limit)
    bytesSent = DL_I2C_fillControllerTXFIFO(I2C_INST, databuf, totalLen);

    // Tell the controller we intend to send 9 bytes total
    DL_I2C_startControllerTransfer(I2C_INST, ADDR, DL_I2C_CONTROLLER_DIRECTION_TX, totalLen);

    // Push the remaining byte(s) as the FIFO frees up during transmission
    while (bytesSent < totalLen) {
        if (!DL_I2C_isControllerTXFIFOFull(I2C_INST)) {
            bytesSent += DL_I2C_fillControllerTXFIFO(I2C_INST, &databuf[bytesSent], totalLen - bytesSent);
        }
    }

    // Wait for completion
    while (DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_BUSY_BUS);
    while (!(DL_I2C_getControllerStatus(I2C_INST) & DL_I2C_CONTROLLER_STATUS_IDLE));
  
}

void si5351_set_r_div(uint8_t msynth_num, enum R_DIV div){
  si5351_write_sub_reg(44+(msynth_num*8), div, 6, 4, false);
}

void si5351_set_phase_offset(uint8_t msynth_num, uint8_t quarter_periods){
    quarter_periods&=0x7F;
    si5351_write_reg(165+msynth_num, quarter_periods);
}

void si5351_set_vhf_mode(uint8_t msynth_num, bool vhf_mode){
    // MSx_P1=0; MSx_P2=0; MSx_p3=1; MSx_INT=1; MSx_DIVBY4[1:0]=0b11;
}

uint32_t si5351_reference=24000000;

void si5351_set_reference(uint32_t freq){
  si5351_reference=freq;
}


// -----------------------------------------------------------------------------
// Math & High-Level Frequency Calculation
// -----------------------------------------------------------------------------

// Farey sequence-based rational approximation of numbers.
// Per Magnusson, 2024, 2025
// MIT licence, http://www.opensource.org/licenses/mit-license.php

// from https://axotron.se/blog/fast-algorithm-for-rational-approximation-of-floating-point-numbers/
// Find the best rational approximation to a number between 0 and 1.
//
// target - a number between 0 and 1 (inclusive)
// maxdenom - the maximum allowed denominator
//
// The algorithm is based on Farey sequences/fractions. See
// https://web.archive.org/web/20181119092100/https://nrich.maths.org/6596
// a, b, c, d notation from
// https://en.wikipedia.org/wiki/Farey_sequence is used here (not
// from the above reference). I.e. narrow the interval between a/b
// and c/d by splitting it using the mediant (a+c)/(b+d) until we are 
// close enough with either endpoint, or we have a denominator that is
// bigger than what is allowed.
// Start with the interval 0 to 1 (i.e. 0/1 to 1/1).
// A simple implementation of just calculating the mediant (a+c)/(b+d) and
// iterating with the mediant replacing the worst value of a/b and c/d is very
// inefficient in cases where the target is close to a rational number
// with a small denominator, like e.g. when approximating 10^-6.
// The straightforward algorithm would need about 10^6 iterations as it 
// would try all of 1/1, 1/2, 1/3, 1/4, 1/5 etc. To resolve this slow
// convergence, at each step, it is calculated how many times the 
// interval will need to be narrowed from the same side and all those 
// steps are taken at once.
rational_t rational_approximation(double target, uint32_t maxdenom)
{
  rational_t retval;
  double mediant;  
  double N, Ndenom, Ndenom_min;
  uint32_t a = 0, b = 1, c = 1, d = 1, ac, bd, Nint;
  const int maxIter = 100;
 
  if(target > 1) {
    retval.numerator = 1;
    retval.denominator = 1;
    return retval;
  }
  if(target < 0) {
    retval.numerator = 0;
    retval.denominator = 1;
    return retval;
  }
  if(maxdenom < 1) {
    maxdenom = 1;
  }
 
  mediant = 0;
  Ndenom_min = 1/((double) 10*maxdenom);
  int ii = 0;
  
  while(1) {
    ac = a+c;
    bd = b+d;
    if(bd > maxdenom || ii > maxIter) {
      if(target - a/(double)b < c/(double)d - target) {
        ac = a; bd = b;
      } else {
        ac = c; bd = d;
      }
      break;
    }
    ii++;
    mediant = ac/(double)bd;
    if(target < mediant) {
      Ndenom = target * (double)b - (double)a;
      if(Ndenom < Ndenom_min) {
        ac = a; bd = b; break;
      }
      N = (c - target * (double)d)/Ndenom;
      Nint = floor(N);
      if(Nint < 1) Nint = 1;
      if(d + Nint*b > maxdenom) {
        N = (maxdenom - d)/(double)b;
        Nint = floor(N);
      }
      c = c + Nint*a;
      d = d + Nint*b;
    } else {
      Ndenom = (double)c - target * (double)d;
      if(Ndenom < Ndenom_min) {
        ac = c; bd = d; break;
      }
      N = (target * (double)b - a)/Ndenom;
      Nint = floor(N);
      if(Nint < 1) Nint = 1;
      if(b + Nint*d > maxdenom) {
        N = (maxdenom - b)/(double)d;
        Nint = floor(N);
      }
      a = a + Nint*c;
      b = b + Nint*d;
    }
  }
 
  retval.numerator = ac;
  retval.denominator = bd;
  retval.iterations = ii;
  return retval;
}

#define VCO_MIN 600000000 //600MHz
#define VCO_MAX 900000000 //900MHz

uint32_t si5351_calc_settings(uint32_t freq, uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d){
  //xtal->clkin->pll (multiplies clkin by pll_n) -> multisynth divider (divides by integer d) -> output
  
  //find bounds for "multisynth" divider
  //d value must be an even integer to reduce jitter as much as possible
  uint16_t d_min = 2*(VCO_MIN/(2*freq)); 
  uint16_t d_max = 2*(VCO_MAX/(2*freq)); 

  uint32_t min_error = si5351_reference;
  uint32_t min_d = d_min; // Initialize to prevent uninitialized usage
  
  //find divider value that minimizes PLL multiplication value needed
  for(int div=d_min; div<d_max+1; div+=2){
    uint32_t error = (div*freq)%si5351_reference;
    if (error<min_error){
      min_error=error;
      min_d=div;
    }
  }
  
  *d=min_d;

  double pll_n=(double)(min_d*freq)/si5351_reference;
  *a=(int32_t)floor(pll_n); //integer component of multiplier is just the integer component
  double frac_div=pll_n - *a; //extract just fractional component

  rational_t rational_frac_div = rational_approximation(frac_div, (1<<20)); //find b, c such that b/c is the fractional component

  *b = rational_frac_div.numerator;
  *c = rational_frac_div.denominator;

  uint32_t fout_real = (uint32_t)(si5351_reference*(*a+(double)*b/(*c))/(double)min_d); //compute error
  return freq-fout_real; 
}


// -----------------------------------------------------------------------------
// Radio Application Functions (WSPR/JS8)
// -----------------------------------------------------------------------------

void radio_init() {
    si5351_init();
    //random issue: setting outputs to false from the start results in no signal, but this works fine now
    si5351_set_output(TX_OUTPUT_PIN_1, true, true, PLL_A, false, SRC_MS, DRV_8MA);
    si5351_set_output(TX_OUTPUT_PIN_2, true, true, PLL_A, true, SRC_MS, DRV_8MA); //invert this
    si5351_mask_enable(0x00);
}

void start_output(void) {
    si5351_mask_enable(0x03);
}

void stop(void) {
    si5351_mask_enable(0x00);
}

void change_freq(uint32_t new_a, uint32_t new_b, uint32_t new_c, uint32_t new_d) {
    static uint32_t prev_d = 0;
    if (new_d != prev_d) {
      prev_d = new_d;
      si5351_set_div(TX_OUTPUT_PIN_1, new_d, 0, 1);
      si5351_set_div(TX_OUTPUT_PIN_2, new_d, 0, 1);
    }
    si5351_set_pll(PLL_A, new_a, new_b, new_c);
}

