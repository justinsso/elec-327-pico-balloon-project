#include "ti_msp_dl_config.h"
#include <ti/devices/msp/msp.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <string.h>
#include <stdio.h>
#include <stdbool.h>

#define EN_DEBUG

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


volatile bool g_adc_conv_done = false;
volatile bool g_timg0_wkup = false;

volatile uint16_t g_sol_mv = 0;
volatile uint16_t g_cap_mv = 0;
volatile uint16_t g_vmcu_mv = 0;

uint16_t g_ctr_load = 0;

void ADC12_1_INST_IRQHandler(void)
{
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

void TIMG0_IRQHandler(void)
{
    switch (TIMG0->CPU_INT.IIDX) {
        case GPTIMER_CPU_INT_IIDX_STAT_Z: // Counted down to zero event.
            g_timg0_wkup = true;
            break;
        default:
            break;
    }
}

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

void set_TIMG0_period(uint16_t period){
    TIMG0->COUNTERREGS.LOAD = period;
    g_ctr_load = period;
}

int main(void)
{
    SYSCFG_DL_init();
    NVIC_EnableIRQ(TIMG0_INT_IRQn);
    NVIC_EnableIRQ(ADC12_1_INST_INT_IRQN);

    set_TIMG0_period(16434);

    // let VREF stabilize - there's some startup time
    while (DL_VREF_CTL1_READY_NOTRDY == DL_VREF_getStatus(VREF));

    debug_puts("Started!");
    
    while (1) {
        if (g_adc_conv_done){
            debug_printf("raw solar reading: %d\n", g_sol_mv);
            debug_printf("raw capacitor reading: %d\n", g_cap_mv);
            debug_printf("raw vmcu reading: %d\n", g_vmcu_mv);
            delay_cycles(32000); //short delay before sleep to make signal integrity better
        }
        if (g_timg0_wkup) {
            DL_GPIO_clearPins(GPIOA, GPIO_CAP_MON_EN_PIN); //enable monitor mosfet
            DL_ADC12_enableConversions(ADC12_1_INST); //enable conversions - I think this is necessary
            DL_ADC12_startConversion(ADC12_1_INST); //trigger ADC to start conversion
            g_timg0_wkup = false;
        }
        TIMG0->COUNTERREGS.CTR = g_ctr_load;
        __WFI();
    }
}