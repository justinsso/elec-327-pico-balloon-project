#include "ti_msp_dl_config.h"

// Math constants based on your hardware design
#define VREF_VOLTAGE 1.4f
#define ADC_MAX_VAL 4095.0f
#define DIVIDER_RATIO 0.233f

// Function prototypes
float read_solar_voltage(void);
float read_supercap_voltage(void);

int main(void)
{
    SYSCFG_DL_init();

    // 1. Wait for the 1.4V Internal VREF to stabilize before doing anything
    while (DL_VREF_CTL1_READY_NOTRDY == DL_VREF_getStatus(VREF));

    while (1) {
        
        // Read the voltages
        float current_solar_v = read_solar_voltage();
        float current_cap_v = read_supercap_voltage();

        // --- STATE MACHINE LOGIC GOES HERE ---
        // Example: if (current_cap_v < 3.0) { enter_sleep_mode(); }
        // -------------------------------------
        
        // Add a delay here depending on your loop requirements
    }
}

float read_solar_voltage(void)
{
    // Start conversion on the SOL_MON channel (Assumes it's configured as MEM_IDX_1 in SysConfig)
    DL_ADC12_startConversion(ADC12_1_INST);

    // Wait for the conversion to complete
    while (DL_ADC12_getPendingInterrupt(ADC12_1_INST) != DL_ADC12_IIDX_MEM1_RESULT_LOADED);

    // Grab the raw 0-4095 integer
    uint16_t raw_adc = DL_ADC12_getMemResult(ADC12_1_INST, DL_ADC12_MEM_IDX_1);

    // Calculate the actual solar voltage
    float pin_voltage = (raw_adc / ADC_MAX_VAL) * VREF_VOLTAGE;
    float real_voltage = pin_voltage / DIVIDER_RATIO;

    return real_voltage;
}

float read_supercap_voltage(void)
{
    // 1. Turn ON the MOSFET by pulling the Open-Drain pin LOW
    DL_GPIO_clearPins(GPIO_PORT, GPIO_CAP_MON_EN_PIN);

    // 2. Tiny delay to let the MOSFET fully open and voltage stabilize
    delay_cycles(32000); // Adjust this delay based on your clock speed

    // 3. Start conversion on the CAP_MON channel (Assumes MEM_IDX_0)
    DL_ADC12_startConversion(ADC12_1_INST);

    // 4. Wait for the conversion to complete
    while (DL_ADC12_getPendingInterrupt(ADC12_1_INST) != DL_ADC12_IIDX_MEM0_RESULT_LOADED);

    // 5. Grab the raw integer
    uint16_t raw_adc = DL_ADC12_getMemResult(ADC12_1_INST, DL_ADC12_MEM_IDX_0);

    // 6. Turn OFF the MOSFET to save power by setting the pin HIGH (Floating)
    DL_GPIO_setPins(GPIO_PORT, GPIO_CAP_MON_EN_PIN);

    // 7. Calculate the actual supercap voltage
    float pin_voltage = (raw_adc / ADC_MAX_VAL) * VREF_VOLTAGE;
    float real_voltage = pin_voltage / DIVIDER_RATIO;

    return real_voltage;
}