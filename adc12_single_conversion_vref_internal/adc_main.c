#include "ti_msp_dl_config.h"
#include <ti/devices/msp/msp.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <string.h>
#include <stdio.h>
#include <stdbool.h>

#define VREF_VOLTAGE 1400
#define ADC_MAX_VAL 4095
#define DIVIDER_RATIO 0.233f


volatile bool g_adc_conv_done = false;
volatile bool g_timg0_wkup = false;

volatile uint16_t g_raw_adc_sol = 0;
volatile uint16_t g_raw_adc_cap = 0;
volatile uint16_t g_raw_adc_vmcu = 0;

void ADC12_1_INST_IRQHandler(void)
{
    switch (DL_ADC12_getPendingInterrupt(ADC12_1_INST)) {
        case DL_ADC12_IIDX_MEM2_RESULT_LOADED:
            g_adc_conv_done = true;
            g_raw_adc_sol = DL_ADC12_getMemResult(ADC12_1_INST, DL_ADC12_MEM_IDX_0);
            g_raw_adc_cap = DL_ADC12_getMemResult(ADC12_1_INST, DL_ADC12_MEM_IDX_1);
            g_raw_adc_vmcu = DL_ADC12_getMemResult(ADC12_1_INST, DL_ADC12_MEM_IDX_2);
            DL_GPIO_setPins(GPIOA, GPIO_CAP_MON_EN_PIN); //disable monitor mosfet
            DL_ADC12_disableConversions(ADC12_1_INST); //disable ADC to save power??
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

void init_TIMG0(void){
    /* --------------------------------------------------------------------- */
    /* Timer module and Sleep Mode Initialization */
    // 1. Step 1 is always to reset and enable
    TIMG0->GPRCM.RSTCTL = (GPIO_RSTCTL_KEY_UNLOCK_W | GPIO_RSTCTL_RESETSTKYCLR_CLR | GPIO_RSTCTL_RESETASSERT_ASSERT);
    TIMG0->GPRCM.PWREN = (GPIO_PWREN_KEY_UNLOCK_W | GPIO_PWREN_ENABLE_ENABLE);
    delay_cycles(16); // delay to enable module to turn on and reset

    // 2. Step 2 is to choose the desired clock. We want UPCLK (LFCLK) so we can use a LPM
    // TIMG0->CLKSEL = GPTIMER_CLKSEL_BUSCLK_SEL_ENABLE;
    TIMG0->CLKSEL = GPTIMER_CLKSEL_LFCLK_SEL_ENABLE;

    // 3. By default, the timer counts down to zero and then stops. Configure it to repeat.
    TIMG0->COUNTERREGS.CTRCTL = GPTIMER_CTRCTL_REPEAT_REPEAT_1;

    // 4. Enable timer interrupt when we reach 0
    TIMG0->CPU_INT.IMASK |= GPTIMER_CPU_INT_IMASK_Z_SET;

    // 5. Enable the clock input to the timer. (The timer itself is still not enabled!)
    TIMG0->COMMONREGS.CCLKCTL = GPTIMER_CCLKCTL_CLKEN_ENABLED;

    TIMG0->COUNTERREGS.LOAD = 32768; // 1 second delay for now
    TIMG0->COUNTERREGS.CTRCTL |= (GPTIMER_CTRCTL_EN_ENABLED);
    NVIC_EnableIRQ(TIMG0_INT_IRQn); // Enable the timer interrupt
}

void init_sleep_mode(void){
    // 6. Set sleep to be STANDBY (Rev 2025 TRM p. 227, also 2.4.2 Operating Mode Selection)
    SYSCTL->SOCLOCK.PMODECFG = SYSCTL_PMODECFG_DSLEEP_STANDBY;
    SCB->SCR |= SCB_SCR_SLEEPDEEP_Msk;
    // Set sleep to be STANDBY1 (Rev 2025 TRM Table 2-9. MSPM0Gxx ULPCLK by Operating Mode)
    SYSCTL->SOCLOCK.MCLKCFG |= SYSCTL_MCLKCFG_STOPCLKSTBY_ENABLE;
    //we're going to use STANDBY1 for the lowest power

}

int main(void)
{
    SYSCFG_DL_init();
    NVIC_EnableIRQ(TIMG0_INT_IRQn);
    NVIC_EnableIRQ(ADC12_1_INST_INT_IRQN);
    //init_TIMG0();
    init_sleep_mode();

    // let VREF stabilize - there's some startup time
    while (DL_VREF_CTL1_READY_NOTRDY == DL_VREF_getStatus(VREF));

    debug_puts("Started!");
    
    while (1) {
        if (g_adc_conv_done){
            debug_printf("raw solar reading: %d\n", g_raw_adc_sol);
            debug_printf("raw capacitor reading: %d\n", g_raw_adc_cap);
            debug_printf("raw vmcu reading: %d\n", g_raw_adc_vmcu);
        }
        if (g_timg0_wkup) {
            DL_GPIO_clearPins(GPIOA, GPIO_CAP_MON_EN_PIN); //enable monitor mosfet
            DL_ADC12_enableConversions(ADC12_1_INST); //enable conversions - I think this is necessary
            DL_ADC12_startConversion(ADC12_1_INST); //trigger ADC to start conversion
            g_timg0_wkup = false;
        }
         
        __WFI();
    }
}