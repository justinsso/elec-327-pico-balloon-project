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

#include "bme280.h"

/* ---------------- To-do list ---------------------------------- */
//get I2C interrupts working
//get RTC working
//get rest of state machine working
//get boost converter working - this is not part of the MVP, but may eventually re-working some sleep things since when boosting, we need a high clock speed to generate the PWM frequency

/* ---------------- Configuration ---------------------------------- */
  

#define PRINT_DEBUG //comment out to disable debug messages (debug messages cost some time and power)
//#define BLINK_DEBUG //whether to use debug led blinks to communicate state

#define TRANSMISSION_START_MINUTE 0 //start at this absolute minute (or a multiple)
#define TRANSMISSION_INTERVAL 10 //in minutes
#define WSPR_TMR_RELOAD 22356 //0.68266 second reload time for WSPR transmission timer
#define JS8_TMR_RELOAD 

/* Radio base frequency (Hz)*/
#define WSPR_20M_BASE_FREQ   14097000u
#define WSPR_10M_BASE_FREQ   28126000u
#define WSPR_20M_CHAN
#define WSPR_10M_CHAN

#define JS8_20M_BASE_FREQ 14078000u
#define JS8_10M_BASE_FREQ 

#include "printf.h"
#include "debug.h" //must go after PRINT_DEBUG definition

//power thresholds


//ADC and power monitor settings
#define VREF_VOLTAGE_MV 1400
#define ADC_MAX_VAL 4095
#define DIV_RATIO_SOL 4
#define DIV_RATIO_CAP 4
#define DIV_RATIO_VMCU 3

//voltage calculation in mV is V=(raw*k)>>10
//bitshift divides by 1024
#define K_SOL ((1024*VREF_VOLTAGE_MV*DIV_RATIO_SOL)/ADC_MAX_VAL)
#define K_CAP ((1024*VREF_VOLTAGE_MV*DIV_RATIO_CAP)/ADC_MAX_VAL)
#define K_VMCU ((1024*VREF_VOLTAGE_MV*DIV_RATIO_VMCU)/ADC_MAX_VAL)




/* ---------------- Globals and state ----- */

//flags
static volatile bool g_timg0_wkup = false;
static volatile bool g_rtc_wkup = false;
static volatile bool g_adc_conv_done = false;
static volatile bool g_gps_data_recvd = false;


//state tracking
static volatile uint32_t g_gps_bytes_seen = 0;

static volatile uint16_t g_sol_mv = 0;
static volatile uint16_t g_cap_mv = 0;
static volatile uint16_t g_vmcu_mv = 0;

//time
static volatile uint32_t g_unix_time = 0; //stores time in seconds since unix epoch
// There is also an RTC onboard, but since it does not allow alarms with second precision, we either need to keep a counter or query the RTC each wakeup
// Software allows us some more control and portability but will increase power slightly
// but since we also need monitoring at a period from several minutes to every millisecond, it is simpler (and better for now) to use a periodic 1.024kHz
// interrupt and count the unix time from that

//rtc timing
#define RTC_TICKS_PER_SEC (1024)
// rtc ctr
static volatile uint32_t g_rtc_tick_ctr = 0;
    

bool g_boost_mode = false;
uint32_t g_wkup_tick_ctr = 0;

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
led_state_t led_state = {.counter = 0, .mode=LED_BLINK_FAST, .position=0, .off_time=0, .on_time=0};

// start the ADC conversion to monitor 
void adc_start_mon(){
    DL_GPIO_clearPins(GPIOA, GPIO_CAP_MON_EN_PIN); //enable monitor mosfet
    DL_ADC12_enableConversions(ADC12_1_INST); //enable conversions - I think this is necessary
    DL_ADC12_startConversion(ADC12_1_INST); //trigger ADC to start conversion
}

void init_bme(){
    DL_GPIO_setPins(GPIOA, GPIO_SENS_VDD_PIN);
    DL_GPIO_clearPins(GPIOA, GPIO_TX_PWR_EN_PIN);
    delay_cycles(16000);
    bme280Init();
}

void print_bme(){
    int BME280_temp = 0;
    int BME280_humidity = 0;
    int BME280_pressure = 0;
    bme280ReadValues(&BME280_temp, &BME280_pressure, &BME280_humidity);
    debug_printf("BME280 readings: \r\n");
    debug_printf("Temperature: %d \r\n", BME280_temp);
    debug_printf("Pressure: %d \r\n", BME280_pressure);
    debug_printf("Humidity: %d \r\n", BME280_humidity);
}

/* ---------------- main ------------------------------------------------- */

int main(void) {
    SYSCFG_DL_init();
    DL_GPIO_clearPins(GPIOA, GPIO_DEBUG_LED_PIN);
    #ifdef PRINT_DEBUG
    debug_init();
    #endif

    //NVIC stuff

    NVIC_ClearPendingIRQ(ADC12_1_INST_INT_IRQN);
    NVIC_EnableIRQ(ADC12_1_INST_INT_IRQN);

    NVIC_ClearPendingIRQ(UART_DEBUG_INST_INT_IRQN);
    NVIC_EnableIRQ(UART_DEBUG_INST_INT_IRQN);

    // NVIC RTC
    // no need to enable interrupt - set under interrupt configuration in syscfg rtc 
    NVIC_ClearPendingIRQ(RTC_INT_IRQn); // not done in DL example code
    NVIC_EnableIRQ(RTC_INT_IRQn);
    
    // start counting 
    DL_RTC_enableClockControl(RTC); // 1st checkbox under syscfg rtc calendar settings
    uint32_t last_event_time = 0;
    init_bme();
    while (1){
        // RTC testing block
        
        if (g_rtc_wkup) {
            g_rtc_wkup = false;
            #ifdef BLINK_DEBUG
            debug_led_update(&led_state);
            #endif           
        }

        if (g_unix_time >= last_event_time+1){
            adc_start_mon();
            print_bme();
            last_event_time = g_unix_time;
        }


        
        if (g_adc_conv_done){
            
            // Add logic to sleep/change state here if voltage too low?

            debug_printf("solar reading: %d mV\n", g_sol_mv);
            debug_printf("capacitor reading: %d mV\n", g_cap_mv);
            debug_printf("vmcu reading: %d mV\n", g_vmcu_mv);
            
            #ifndef BLINK_DEBUG
            DL_GPIO_togglePins(GPIOA, GPIO_DEBUG_LED_PIN);
            #endif            
            
            g_adc_conv_done = false;
        }

        #ifdef PRINT_DEBUG
        // wait for debug queue to empty, wait for hardware UART to finish transmission
        // if we're not debugging, we need to turn this off for power saving
        while (debug_queue_not_empty() || DL_UART_Main_isBusy(UART_DEBUG_INST));
        #endif
        
        __WFI();
    }
}

/* ---------------- IRQ handlers ---------------------------------------- */

//by default off, and used to trigger tone changes for transmission
void TIMG0_IRQHandler(void){
    switch (TIMG0->CPU_INT.IIDX) {
        case GPTIMER_CPU_INT_IIDX_STAT_Z: // Counted down to zero event.
            g_timg0_wkup = true;
            break;
        default:
            break;
    }
}

void RTC_IRQHandler(void) {
    switch (DL_RTC_getPendingInterrupt(RTC)) {
        case DL_RTC_IIDX_PRESCALER0: 
            g_rtc_wkup = true;
            g_rtc_tick_ctr++;
            if (g_rtc_tick_ctr >= RTC_TICKS_PER_SEC) {
                g_rtc_tick_ctr = 0; // Reset for the next n seconds
                g_unix_time += 1;
            }
            break;
        default:
            break;
    }
}

/* ---------------- ADC interrupt ----------------------------- */

void ADC12_1_INST_IRQHandler(void){
    switch (DL_ADC12_getPendingInterrupt(ADC12_1_INST)) {
        case DL_ADC12_IIDX_MEM2_RESULT_LOADED: {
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
        }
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