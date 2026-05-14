#include "ti_msp_dl_config.h"
#include "stdio.h"

#define VREF_VOLTAGE 1.4f
#define ADC_MAX_VAL 4095.0f
#define DIVIDER_RATIO 0.233f

void read_all_voltages(void);

// !!!!! DELETE LATER
void voltage_test(void);

volatile float solar_v = 1.0f;
volatile float supercap_v = 0.0f;

int main(void)
{
    SYSCFG_DL_init();

    // let VREF stabilize - there's some startup time, can set up a delay in syscfg
    while (DL_VREF_CTL1_READY_NOTRDY == DL_VREF_getStatus(VREF));
    
    while (1) {
        
        // Read both voltages in one shot
        read_all_voltages();
         
        // Bump this back up to 32,000,000 so the debugger's 
        // "Continuous Refresh" feature works smoothly!
        delay_cycles(32000000);
    }
}



void read_all_voltages(void)
{
    /*
    // 1. Turn ON the MOSFET for the supercap divider
     DL_GPIO_clearPins(GPIO_PORT, GPIO_CAP_MON_EN_PIN);

    // 2. Tiny delay to let the MOSFET fully open
    delay_cycles(32000); 
    */

    // 3. Trigger the sequence (ADC will convert MEM0, then MEM1)
    DL_ADC12_startConversion(ADC12_1_INST);

    // 4. Wait for MEM1 (the final conversion) to load. 
    // Because MEM0 has a higher priority, getPendingInterrupt() will safely 
    // catch and clear MEM0 first, then catch and clear MEM1, breaking the loop.
    while (DL_ADC12_getPendingInterrupt(ADC12_1_INST) != DL_ADC12_IIDX_MEM1_RESULT_LOADED);

    // 5. Grab BOTH raw integers immediately
    uint16_t raw_cap = DL_ADC12_getMemResult(ADC12_1_INST, DL_ADC12_MEM_IDX_0);
    uint16_t raw_sol = DL_ADC12_getMemResult(ADC12_1_INST, DL_ADC12_MEM_IDX_1);

    // 6. Turn OFF the MOSFET to save power
    // DL_GPIO_setPins(GPIO_PORT, GPIO_CAP_MON_EN_PIN);

    // 7. Calculate the actual voltages
    supercap_v = ((raw_cap / ADC_MAX_VAL) * VREF_VOLTAGE) / DIVIDER_RATIO;
    solar_v    = ((raw_sol / ADC_MAX_VAL) * VREF_VOLTAGE) / DIVIDER_RATIO;
}

void read_supercap_voltage(void)
{
    DL_ADC12_startConversion(ADC12_1_INST);
    while (DL_ADC12_getPendingInterrupt(ADC12_1_INST) != DL_ADC12_IIDX_MEM0_RESULT_LOADED);


}

// temporary function for testing
void voltage_test(void)
{
    // 1. Turn ON the MOSFET
    DL_GPIO_clearPins(GPIO_PORT, GPIO_CAP_MON_EN_PIN);
    delay_cycles(32000); 

    // 2. Trigger the Sequence (0 to 1)
    DL_ADC12_startConversion(ADC12_1_INST);

    // 3. THE BULLETPROOF WAIT: 
    // Simply check if the ADC engine is currently busy converting.
    // As soon as the sequence finishes, it goes to sleep and breaks this loop.
    while (DL_ADC12_getStatus(ADC12_1_INST) == DL_ADC12_STATUS_CONVERSION_ACTIVE);

    // 4. Read the memory directly (No flags to clear!)
    uint16_t raw_cap = DL_ADC12_getMemResult(ADC12_1_INST, DL_ADC12_MEM_IDX_0);
    uint16_t raw_sol = DL_ADC12_getMemResult(ADC12_1_INST, DL_ADC12_MEM_IDX_1);

    // 5. Turn OFF the MOSFET
    DL_GPIO_setPins(GPIO_PORT, GPIO_CAP_MON_EN_PIN);

    // 6. Calculate voltages
    supercap_v = ((raw_cap / ADC_MAX_VAL) * VREF_VOLTAGE) / DIVIDER_RATIO;
    solar_v    = ((raw_sol / ADC_MAX_VAL) * VREF_VOLTAGE) / DIVIDER_RATIO;
}