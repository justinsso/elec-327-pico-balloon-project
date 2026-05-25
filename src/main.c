//Architecture:
//TIMG8 fires an interrupt ~every milisecond and the program determines what to do with it based on state
//If it's running the boost converter, it will run the ADC conversion every milisecond to update voltages and close the loop
//If it's not and just needs to monitor the power, every 30s will trigger an ADC read for monitoring
//Also used to update the debug LED if enabled
//

#include <stdint.h>
#include <stdbool.h>

#include "ti_msp_dl_config.h"

#include "gps_uart.h"
#include "gps_parse.h"

#include "si5351lib.h"
#include "wspr.h"

/* ---------------- Configuration ---------------------------------- */
/*  */

#define PRINT_DEBUG //comment out to disable debug messages (debug messages cost some time and power)
#define BLINK_DEBUG //whether to use debug led blinks to communicate state

#define TRANSMISSION_START_MINUTE 0 //start at this absolute minute (or a multiple)
#define TRANSMISSION_INTERVAL 10 //in minutes

/* Radio base frequency (Hz)*/
#define FREQ_20M_BASE   14097000u
#define FREQ_10M_BASE   28126000u

#include "printf.h"
#include "debug.h" //must go after PRINT_DEBUG definition

//power thresholds


#define VREF_VOLTAGE_MV 1400
#define ADC_MAX_VAL 4095
#define DIV_RATIO_SOL 4
#define DIV_RATIO_CAP 4
#define DIV_RATIO_VMCU 3

//voltage calculation is V=(raw*k)>>10
//bitshift divides by 1024
#define K_SOL ((1024*VREF_VOLTAGE_MV*DIV_RATIO_SOL)/ADC_MAX_VAL)
#define K_CAP ((1024*VREF_VOLTAGE_MV*DIV_RATIO_CAP)/ADC_MAX_VAL)
#define K_VMCU ((1024*VREF_VOLTAGE_MV*DIV_RATIO_VMCU)/ADC_MAX_VAL)


/* ---------------- Globals and state ----- */

//flags
static volatile bool g_timg0_wkup = false;
static volatile bool g_timg8_wkup = false;
static volatile bool g_adc_conv_done = false;
static volatile bool g_gps_data_recvd = false;

static volatile uint32_t g_gps_bytes_seen = 0;

static volatile uint16_t g_sol_mv = 0;
static volatile uint16_t g_cap_mv = 0;
static volatile uint16_t g_vmcu_mv = 0;

typedef enum {
    SYS_INIT,
    SYS_WAIT,
    SYS_PREP_TX,
    SYS_TX,
} sys_state_t;

typedef enum {
    PWR_HIGH,
    PWR_MED,
    PWR_LOW
} pwr_state_t;

pwr_state_t pwr_state = PWR_MED;
sys_state_t sys_state = SYS_INIT;

/* ---------------- UART_0 debug printf helpers -------------------------- */

/* non-blocking single-byte transmit on UART_1 (debug backchannel). */



/* ---------------- main ------------------------------------------------- */

int main(void) {
    SYSCFG_DL_init();

    //NVIC stuff

    while (1){
        if (g_timg8_wkup) {
            
        }
    }
}

/* ---------------- IRQ handlers ---------------------------------------- */

void TIMG0_IRQHandler(void){
    switch (TIMG0->CPU_INT.IIDX) {
        case GPTIMER_CPU_INT_IIDX_STAT_Z: // Counted down to zero event.
            g_timg0_wkup = true;
            break;
        default:
            break;
    }
}

void TIMG8_IRQHandler(void){
    switch (TIMG8->CPU_INT.IIDX) {
        case GPTIMER_CPU_INT_IIDX_STAT_Z: // Counted down to zero event.
            g_timg8_wkup = true;
            break;
        default:
            break;
    }
}

// TODO: RTC IRQ

/* ---------------- ADC interrupt ----------------------------- */

void ADC12_1_INST_IRQHandler(void){
    switch (DL_ADC12_getPendingInterrupt(ADC12_1_INST)) {
        case DL_ADC12_IIDX_MEM2_RESULT_LOADED:
            g_adc_conv_done = true;
            volatile uint16_t sol_raw = DL_ADC12_getMemResult(ADC12_1_INST, DL_ADC12_MEM_IDX_0);
            volatile uint16_t cap_raw = DL_ADC12_getMemResult(ADC12_1_INST, DL_ADC12_MEM_IDX_1);
            volatile uint16_t vmcu_raw = DL_ADC12_getMemResult(ADC12_1_INST, DL_ADC12_MEM_IDX_2);
            g_sol_mv = (sol_raw * K_SOL)>>10;
            g_cap_mv = (cap_raw * K_CAP)>>10;
            g_vmcu_mv = (vmcu_raw * K_VMCU)>>10;
            DL_GPIO_setPins(GPIOA, GPIO_CAP_MON_EN_PIN); //disable monitor mosfet
            DL_ADC12_disableConversions(ADC12_1_INST); //disable ADC to save power??
            break;
        default:
            break;
    }
}

/* ---------------- GPS RX interrupt ----------------------------- */

void UART_GPS_INST_IRQHandler(void){
    switch (DL_UART_Main_getPendingInterrupt(UART_GPS_INST)) {
    case DL_UART_MAIN_IIDX_RX: {
        while (!DL_UART_Main_isRXFIFOEmpty(UART_GPS_INST)){ //if there's something still in the FIFO
            uint8_t b = DL_UART_Main_receiveData(UART_GPS_INST); //drain the data and feed it to the parser
            g_gps_bytes_seen++;
            gps_uart_feed_byte(b);
            g_gps_data_recvd = true;
        }
        break;
    }
    default:
        break;
    }
}