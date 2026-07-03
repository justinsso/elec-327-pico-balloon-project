#define PRINT_DEBUG //comment out to disable debug messages (debug messages cost some time and power)
//#define BLINK_DEBUG //whether to use debug led blinks to communicate state

//debug
#include "printf.h"
#include "debug.h" //must go after PRINT_DEBUG definition

//Standard libraries
#include <stdint.h>
#include <stdbool.h>
#include <time.h>

//MSPM0
#include "ti_msp_dl_config.h"

//Other
#include "i2cutil.h"

//GPS
#include "gps_uart.h"
#include "gps_parse.h"

//Transmission
#include "si5351lib.h"
#include "wspr.h"
#include "tx_state_machine.h"

//Sensors
#include "bme280.h"

/* ---------------- To-do list ---------------------------------- */
//Add PCAS initialization to GPS module: https://github.com/micked99/ICT-Wspr-complete-setup/blob/main/ICT_WSPR/ICT_WSPR.ino
//Test high altitude capabilities - test to 150,000m https://github.com/okiedocus/gui_sdr_gps_sim
//do GPS reset while still allowing warm start: https://github.com/dmalnati/picoinf_versioned/blob/main/src/GPS/GPS.h#L2274 https://docs.datagnss.com/rtk-board/files/T-5-1908-001-GNSS_Protocol_Specification-V2.3.pdf
//Only enable serial when necessary
//Add RTC interrupt period adjustment for lower power
//Add power monitoring and management
//Add WWDT reset to save system in case of unexpected crash
//get boost converter working - this is not part of the MVP
//debug telemetry encode
//possibly add frequency randomization
//maybe add JS8 capability

/* ---------------- Configuration ---------------------------------- */

#define TRANSMISSION_INTERVAL_MINUTES 2 //an integer multiple of this MUST be 60
#define TRANSMISSION_INTERVAL_SECONDS (TRANSMISSION_INTERVAL_MINUTES*60) //in seconds 
#define TRANSMISSION_WINDOW_EARLY_THRESHOLD (3*60) //might need a better name
#define TRANSMISSION_PREPARE_TIME 30

// #define WSPR_TMR_RELOAD 22356 //0.68266 second reload time for WSPR transmission timer
// #define JS8_TMR_RELOAD 

/* State machine parameters*/
#define STARTUP_TIME 1 //time from initial power to first GPS aqcuisition (in seconds)
#define DEFAULT_POWER_MONITOR_INTERVAL 1 

/* GPS macros */
#define GPS_OVERRIDE_FIX //overrides finding GPS fix process for debug
#define GPS_TIMEOUT 60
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
//22356
/* packet definitions */
pll_setting_t wspr_base_set[4];
uint8_t wspr_base_packet[WSPR_SYMBOL_COUNT];
fsk_packet_t wspr_base = {
    .fsk_dev = 1.4648,
    .fsk_n = 4,
    .frame_interval_sec = 120,
    .base_freq = 14095600,
    .freq_settings = wspr_base_set,
    .packet = wspr_base_packet,
    .packet_n = WSPR_SYMBOL_COUNT,
    .tx_tmr_load = 22356,
    .tick_delay = 0,
    .encode_method = &tx_encode_wspr_base,
    .enabled = true,
};

pll_setting_t wspr_telem_set[4];
uint8_t wspr_telem_packet[WSPR_SYMBOL_COUNT];
fsk_packet_t wspr_telem = {
    .fsk_dev = 1.4648,
    .fsk_n = 4,
    .frame_interval_sec = 120,
    .base_freq = 14095600,
    .freq_settings = wspr_telem_set,
    .packet = wspr_telem_packet,
    .packet_n = WSPR_SYMBOL_COUNT,
    .tx_tmr_load = 22356,
    .tick_delay = 0,
    .encode_method = &tx_encode_wspr_telem,
    .enabled = true
};

// pll_setting_t js8_part1_set[8];
// uint8_t js8_part1_packet[JS8_SYMBOL_COUNT];
// fsk_packet_t js8_part1 = {
//     .fsk_dev = 1.4648, //figure this out
//     .fsk_n = 8,
//     .frame_interval_sec = 30,
//     .base_freq = 14095600,
//     .freq_settings = js8_part1_set,
//     .packet = js8_part1_packet,
//     .packet_n = WSPR_SYMBOL_COUNT,
//     .tone_change_tmr_reload = 22356, //figure this out
//     .encode_method = &tx_encode_js8_part1,
//     .symbols_sent = 0,
//     .enabled = true,
// };

// pll_setting_t js8_part2_set[8];
// uint8_t js8_part2_packet[JS8_SYMBOL_COUNT];
// fsk_packet_t js8_part2 = {
//     .fsk_dev = 1.4648, //figure this out
//     .fsk_n = 8,
//     .frame_interval_sec = 30,
//     .base_freq = 14095600,
//     .freq_settings = js8_part2_set,
//     .packet = js8_part2_packet,
//     .packet_n = WSPR_SYMBOL_COUNT,
//     .tone_change_tmr_reload = 22356, //figure this out
//     .encode_method = &tx_encode_js8_part2,
//     .symbols_sent = 0,
//     .enabled = true,
// };

#define NUM_PACKETS 2





/* ---------------- Globals and state ----- */

//flags
static volatile bool g_timg0_wkup = false;
static volatile bool g_rtc_wkup = false;
static volatile bool g_adc_conv_done = false;
static volatile bool g_gps_wkup = false;

bool g_boost_mode = false;


//state tracking

typedef enum {
    SYS_INIT, //initializing
    SYS_WAIT, //waiting for next transmit alarm
    SYS_GET_FIX, //waiting for GPS fix
    SYS_PREP_SENS,
    SYS_READ_SENS,
    SYS_PREP_TX, //waiting until (now-synched time reaches a valid transmit window)
    SYS_TX,
} sys_state_t;

typedef enum {
    PWR_HIGH,
    PWR_MED,
    PWR_LOW
} pwr_state_t;

tx_state_t tx_state = {.packet_idx = 0, .tx_completed = false, .tx_fail = false, .num_packets = NUM_PACKETS, .symbols_sent = 0, .si5351_on = false};
pwr_state_t pwr_state = PWR_MED;
sys_state_t sys_state = SYS_INIT;
led_state_t led_state = {.counter = 0, .mode=LED_BLINK_FAST, .position=0, .off_time=0, .on_time=0};

gps_fix_t filler_gps_fix = {
    .latitude_deg = 35.804448,
    .longitude_deg = -78.717362, 
    .altitude_m = 0,
    .speed_knots = 0,
    .valid = true,
    .fix_quality = 1,
    .satellites_tracked = 6,
    .hours = 17,
    .minutes = 9,
    .seconds = 0,
    .day = 24,
    .month = 6,
    .year = 2026,
    .rmc_count = 0,
    .gga_count = 0,
    .bad_count = 0,
};

sensor_data_t sensors; //TODO: fill with default values

static volatile uint32_t g_gps_bytes_seen = 0;

static volatile uint16_t g_sol_mv = 0;
static volatile uint16_t g_cap_mv = 0;
static volatile uint16_t g_vmcu_mv = 0;

//time
volatile uint32_t g_rtc_ticks_per_second = 1024; //could be modified when changing to a low power mode (not implemented yet)
volatile uint32_t g_rtc_tick_ctr = 0;
volatile uint32_t g_unix_time = 0; //stores time in seconds since unix epoch
// There is also an RTC onboard, but since it does not allow alarms with second precision, we either need to keep a counter or query the RTC each wakeup
// Software allows us some more control and portability but will increase power slightly
// but since we also need monitoring at a period from several minutes to every millisecond, it is simpler (and better for now) to use a periodic 1.024kHz
// interrupt and count the unix time from that
volatile uint32_t g_alarm1_time = 0; //unix time in the future at which to trigger an alarm event
volatile uint32_t g_alarm2_time = 0;
volatile bool g_alarm1_primed = false;
volatile bool g_alarm2_primed = false;
static volatile uint32_t g_pwr_alarm_time_slow = 0; //time at which to trigger ADC (ADC interrupt does processing tasks)
static volatile uint32_t g_pwr_alarm_interval = DEFAULT_POWER_MONITOR_INTERVAL;
uint32_t gps_timeout_time = 0;

gps_fix_t g_gps_fix;
bool gps_has_gga = false;
bool gps_has_rmc = false;

bool alarm1_triggered(){
    if ((g_unix_time >= g_alarm1_time) && g_alarm1_primed){
        g_alarm1_primed = false;
        return true;
    } else {
        return false;
    }
}

bool alarm2_triggered(){
    if ((g_unix_time >= g_alarm2_time) && g_alarm2_primed){
        g_alarm2_primed = false;
        return true;
    } else {
        return false;
    }
}

static void set_alarm2(uint32_t alarm_time){
    g_alarm2_time = alarm_time;
    g_alarm2_primed = true;
}

// start the ADC conversion to monitor 
void adc_start_mon(){
    DL_GPIO_clearPins(GPIOA, GPIO_CAP_MON_EN_PIN); //enable monitor mosfet
    DL_ADC12_enableConversions(ADC12_1_INST); //enable conversions - I think this is necessary
    DL_ADC12_startConversion(ADC12_1_INST); //trigger ADC to start conversion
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

//TODO: possibly average GPS reading from multiple constellations (though this requires backend changes)
void decode_gps_line(void){
    char line[GPS_UART_LINE_MAX];
    size_t n = gps_uart_take_line(line, sizeof(line));
    if (n > 0) {
        gps_parse_result_t r = gps_process_line(line);

        switch (r) {
            case GPS_PARSE_OK_RMC:
                debug_puts("[diag] NMEA line: ");
                debug_puts(line);
                debug_puts("\n");
                gps_get_fix(&g_gps_fix);
                if (g_gps_fix.valid) {
                    debug_puts("[gps] rmc acquired\n");
                    gps_has_rmc = true;
                }
                break;
            case GPS_PARSE_OK_GGA:
                debug_puts("[diag] NMEA line: ");
                debug_puts(line);
                debug_puts("\n");
                gps_get_fix(&g_gps_fix);
                if (g_gps_fix.valid) {
                    debug_puts("[gps] gga acquired\n");
                    gps_has_gga = true;
                }
                break;
            case GPS_PARSE_BAD:
                debug_printf("[bad] %s\n", line);
                break;
            default:
                break;
        }

        uint32_t ovf = gps_uart_overflow_count();
        static uint32_t s_last_ovf = 0;
        if (ovf != s_last_ovf) {
            debug_printf("[warn] line overflow count = %d\n",
                            (int)ovf);
            s_last_ovf = ovf;
        }
    }
}

//turn on power (and any other things) to gps
void enable_gps(){
    DL_GPIO_clearPins(GPIOA, GPIO_GPS_PWR_EN_PIN); //enable GPS power
    DL_GPIO_clearPins(GPIO_PORT, GPIO_GPS_RST_PIN);
}

//reset and send init commands to gps
void init_gps(){
    DL_GPIO_setPins(GPIO_PORT, GPIO_GPS_RST_PIN);
    //init commands here...
}

//send commands to GPS to shut down, turn off power
void disable_gps(){
    //maybe there's a way to more gracefully turn off the GPS
    //but for now, we'll just cut power
    //TODO: look at how traquito does this
    DL_GPIO_setPins(GPIOA, GPIO_GPS_PWR_EN_PIN);
    DL_GPIO_clearPins(GPIOA, GPIO_GPS_RST_PIN);
}

void set_time_from_fix(void){
    struct tm utc_time = {0};

    utc_time.tm_year = g_gps_fix.year - 1900;
    utc_time.tm_mon = g_gps_fix.month; //does this require correction
    utc_time.tm_mday = g_gps_fix.day;
    utc_time.tm_hour = g_gps_fix.hours;
    utc_time.tm_min = g_gps_fix.minutes;
    utc_time.tm_sec = g_gps_fix.seconds;
    utc_time.tm_isdst = 0;          // Must be 0 for UTC (No Daylight Saving Time)

    g_unix_time = (uint32_t)mktime(&utc_time);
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

    NVIC_ClearPendingIRQ(UART_GPS_INST_INT_IRQN);
    NVIC_EnableIRQ(UART_GPS_INST_INT_IRQN);

    NVIC_ClearPendingIRQ(TX_TIM_INST_INT_IRQN);
    NVIC_EnableIRQ(TX_TIM_INST_INT_IRQN);

    NVIC_ClearPendingIRQ(RTC_INT_IRQn);
    NVIC_EnableIRQ(RTC_INT_IRQn);
    
    DL_RTC_enableClockControl(RTC);

    set_alarm1(STARTUP_TIME);
    sys_state = SYS_WAIT;

    fsk_packet_t *packets[NUM_PACKETS] = {&wspr_base, &wspr_telem};

    //initialize all packets by setting PLL parameters
    for (int i = 0; i < (sizeof(packets)/sizeof(fsk_packet_t*)); i++){
        init_fsk_packet(packets[i]);
    }
    uint32_t next_window = 0; //kind of spaghetti, but needed to expand the scope of one variable
    uint32_t gps_timeout_start = 0;
    bool filler_written = false; //used to fix an issue that occurs when the unix time is sent back to the past when the fix data is overwritten
    bool gps_reset_complete = false;
    while (1){
        /* Interrupt wakeups */
        if (g_rtc_wkup) {
            g_rtc_wkup = false;
            #ifdef BLINK_DEBUG
            debug_led_update(&led_state);
            #endif           
        }
        if (g_timg0_wkup){
            debug_puts("[diag] TIMG0 wakeup\n");
            g_timg0_wkup = false;
            if (sys_state == SYS_TX){
                tx_sm_execute(&tx_state, packets);
            }
        }
        if (g_gps_wkup){
            g_gps_wkup = false;
            //there's something wrong if this triggers w/o gps on
            //currently nothing to do since everything works via the main switch statement
        }
        if (g_adc_conv_done){
            // Add logic to sleep/change state here if voltage too low?

            //add power state machine
            // debug_printf("solar reading: %d mV\n", g_sol_mv);
            // debug_printf("capacitor reading: %d mV\n", g_cap_mv);
            // debug_printf("vmcu reading: %d mV\n", g_vmcu_mv); 
            
            g_adc_conv_done = false;
        }

        /*Power monitoring timer*/
        if ((g_unix_time >= g_pwr_alarm_time_slow) && !g_boost_mode){
            g_pwr_alarm_time_slow = g_unix_time + g_pwr_alarm_interval;
            adc_start_mon(); //slow passive power monitor
            DL_GPIO_togglePins(GPIOA, GPIO_DEBUG_LED_PIN);
            #ifdef PRINT_DEBUG
            if (g_alarm1_time > g_unix_time){
                debug_printf("%d seconds until next alarm\r\n", g_alarm1_time-g_unix_time);
            }
            #endif
        }
        if (g_boost_mode) { //trigger ADC read every tick if in boost mode
            adc_start_mon();
        }
        
        switch (sys_state){
            case SYS_WAIT:{ //default state while waiting between transmissions
                if (alarm1_triggered()){
                    debug_puts("[diag] start TX cycle in SYS_WAIT state\n");
                    //TODO: implement power state policy stuff - needs to go back to sleep and set alarm for later if power is too low
                    sys_state = SYS_GET_FIX;
                    DL_SYSCTL_setPowerPolicySTOP0(); //set power mode to keep PD0 clocks enabled so serial works properly
                    //now we need to wait for GPS to get time and location
                    //maybe GPS UART is usually diabled and we will enable it here - for testing, leave that out until later
                    debug_puts("[diag] enabling GPS\n");
                    enable_gps();
                    gps_reset_complete = false;
                    //TODO: confgure GPS like Traquito does
                    set_alarm1(g_unix_time+1);
                }
                break;
            }
            case SYS_GET_FIX:{ //get a fix from GPS
                #ifdef GPS_OVERRIDE_FIX
                    debug_puts("[diag] GPS overridden\n");
                    gps_has_gga = true;
                    gps_has_rmc = true;
                    g_gps_fix = filler_gps_fix;
                #endif
                if (alarm1_triggered()){ //wait for reset timer
                    debug_puts("[diag] GPS reset complete\n");
                    init_gps();
                    set_alarm2(g_unix_time + GPS_TIMEOUT);
                }
                if (gps_uart_line_ready()){
                    debug_puts(".");
                    decode_gps_line();
                }
                if (gps_has_gga && gps_has_rmc){ //if we have recieved both speed (only in RMC) and altitude (only in GGA), we have a lock
                    gps_has_gga = false;
                    gps_has_rmc = false;
                    debug_puts("[diag] GPS fix acquired\n");
                    //set current time using recieved UTC time
                    #ifdef GPS_OVERRIDE_FIX
                    if (!filler_written){
                        set_time_from_fix();
                        filler_written = true;
                    }
                    #else
                    set_time_from_fix();
                    #endif
                    
                    disable_gps();
                    g_alarm2_primed = false; 
                    
                    sys_state = SYS_PREP_TX;
                    DL_SYSCTL_setPowerPolicySTANDBY1();
                }
                if (alarm2_triggered()) { //if we haven't gotten a fix in a certain time
                    debug_puts("[diag] GPS timeout\n");
                    sys_state = SYS_WAIT;
                    DL_SYSCTL_setPowerPolicySTANDBY1();

                    disable_gps();
                    //other timeout logic?
                    //currently, reset state to SYS_WAIT and set alarm for next interval

                    //or should this find the next transmission window and set alarm for then?
                    set_alarm1(g_alarm1_time + TRANSMISSION_INTERVAL_SECONDS - GPS_TIMEOUT);
                }
                break;
            }
            case SYS_PREP_TX: { //preparing for transmit (this can fit in the previous stage since no delays were needed, etc)
                //determine when next transmission window is
                uint32_t s = 60*TRANSMISSION_INTERVAL_MINUTES; //transmission interval in seconds
                uint32_t r = s - (g_unix_time % s); //seconds until next interval
                bool tx_window_early = (r < TRANSMISSION_WINDOW_EARLY_THRESHOLD);
                next_window = g_unix_time + r;

                debug_printf("[time] next window in %d seconds \r\n", r);
                debug_printf("[time] next window at %d timestamp \r\n", next_window);

                if (tx_window_early) {
                    debug_puts("[diag] Transmit window soon!\n");
                    sys_state=SYS_PREP_SENS;
                    set_alarm1(g_unix_time + 1);

                    //turn on power to I2C devices to read sensors
                    enable_i2c_subsystem();
                } else {
                    debug_puts("[diag] next transmit window too late...\n");
                    debug_puts("[diag] going back to sleep...\n");
                    sys_state=SYS_WAIT;
                    set_alarm1(next_window - TRANSMISSION_PREPARE_TIME);
                }
                break;
            }
            case SYS_PREP_SENS: {
                if (alarm1_triggered()){
                    int ret = 0;
                    ret = bme280Init();
                    if (ret == 0) {
                        debug_puts("BME280 read successful!\n");
                    } else {
                        debug_puts("BME280 read failed :(\n");
                    }
                    sys_state = SYS_READ_SENS;
                    set_alarm1(g_unix_time+1); 
                }
                break;
            }
            case SYS_READ_SENS: { //reading sensors
                if (alarm1_triggered()){
                    debug_puts("[diag] reading sensors\n");
                    //load values into struct
                    sensors.timestamp = g_unix_time;
                    sensors.gps_fix = &g_gps_fix;
                    sensors.solar_mv = g_sol_mv;
                    sensors.main_mv = g_cap_mv;
                    sensors.vmcu_mv = g_vmcu_mv;
                    //read from BME280
                    //TODO: add error checking for sensors
                    
                    bme280ReadValues(&sensors.temperature, &sensors.pressure, &sensors.humidity);

                    printf("temperature: %d degrees C\r\n", sensors.temperature/100);
                    printf("pressure: %d kPa\r\n", sensors.pressure/1000);
                    printf("humidity: %d percent \r\n", sensors.humidity/1000);
                    //turn off sensors
                    disable_i2c_subsystem();
                    //do power policy for packets?
                    //should this be priority-based or something else?
                    
                    //do encoding
                    debug_puts("[diag] encoding packets\n");
                    for (int i = 0; i < (sizeof(packets)/sizeof(fsk_packet_t*)); i++){
                        if (packets[i]->enabled){
                            packets[i]->encode_method(packets[i]->packet, &sensors);
                        }
                    }
                    //and wait for next window
                    sys_state = SYS_TX;
                    set_alarm1(next_window - 1); //give 1 second for transmitter warm-up
                    //obscure bug where system locks up if g_unix_time becomes a time in the past. This likely won't happen in production, but it may be good to get rid of it anyways
                }
                break;
            }
            case SYS_TX: {
                if ((alarm1_triggered() && !tx_state.si5351_on && !tx_state.tx_completed)){ //if we've hit the transmission alarm time
                    debug_puts("[diag] start sending packet...now!\n");
                    tx_sm_execute(&tx_state, packets);
                }
                
                if (tx_state.tx_completed){
                    debug_puts("[diag] transmission completed\n");
                    //tx state machine automatically stops TIMG0 counting and turns off transmitter+I2C devices
                    sys_state = SYS_WAIT;
                    tx_state.tx_completed=false;
                    tx_state.packet_idx=0;
                    //set alarm to next window time
                    uint32_t s = 60*TRANSMISSION_INTERVAL_MINUTES;
                    uint32_t r = s - (g_unix_time % s); //seconds until next interval
                    //check if r is an even minute and bump if not?
                    int32_t alarm_dt = r - TRANSMISSION_PREPARE_TIME;
                    //handle edge case
                    if (alarm_dt < 0){
                        alarm_dt += TRANSMISSION_INTERVAL_SECONDS;
                    }
                    debug_printf("[time] next alarm in %d seconds", alarm_dt);
                    set_alarm1(g_unix_time + alarm_dt);

                    //set packet structs back to normal
                    for (int i = 0; i < (sizeof(packets)/sizeof(fsk_packet_t*)); i++){
                        reset_fsk_packet(packets[i]);
                    }
                }
                break;
            }
            default:{
                break;
            }
        }

        #ifdef PRINT_DEBUG
        // wait for debug queue to empty, wait for hardware UART to finish transmission
        // if we're not debugging, we need to turn this off for power saving
        while (debug_queue_not_empty() || DL_UART_Main_isBusy(UART_DEBUG_INST));
        #endif
        
        //for some reason, WFI prevents GPS reading from working properly
        //__WFI();
    }
}

/* ---------------- IRQ handlers ---------------------------------------- */

//by default off, and used to trigger tone changes for transmission
void TX_TIM_INST_IRQHandler(void){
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
            if (g_rtc_tick_ctr >= g_rtc_ticks_per_second) {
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
            //DL_GPIO_togglePins(GPIOA, GPIO_DEBUG_LED_PIN);
            while (!DL_UART_Main_isRXFIFOEmpty(UART_GPS_INST)){ //if there's something still in the FIFO
                uint8_t b = DL_UART_Main_receiveData(UART_GPS_INST); //drain the data and feed it to the parser
                g_gps_bytes_seen++;
                gps_uart_feed_byte(b);
                g_gps_wkup = true;
            }
            break;
        }
    default:
        break;
    }
}