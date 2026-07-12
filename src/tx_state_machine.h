#ifndef TX_SM_H
#define TX_SM_H

#include "config.h"
#include "debug.h"
#include "si5351lib.h"
#include "gps_parse.h"
#include "ti_msp_dl_config.h"
#include "wspr.h"
#include "power_state_machine.h"
#include <time.h>
#include <stdint.h>
#include <stdbool.h>

#define LFCLK_HZ 32768

extern volatile uint32_t g_unix_time;
extern volatile uint32_t g_alarm1_time;
extern volatile bool g_alarm1_primed;
extern volatile uint32_t g_alarm2_time;
extern volatile bool g_alarm2_primed;

// forward declaration instead of #include "power.h"
struct pwr_state_s;
typedef struct pwr_state_s pwr_state_t;

typedef struct sensor_data_s{
    uint32_t timestamp;
    gps_fix_t *gps_fix;
    uint16_t solar_mv;
    uint16_t main_mv;
    uint16_t vmcu_mv;
    int temperature;
    int pressure;
    int humidity;
    int ambient_light;
    int uv_index;
} sensor_data_t;

typedef struct tx_state_s{
    uint16_t packet_idx; //which packet is currently being sent
    uint16_t num_packets;
    bool tx_completed;
    bool tx_fail;
    uint16_t symbols_sent;
    bool si5351_on;
    uint32_t start_time;
} tx_state_t;

typedef struct fsk_packet_s{
    uint16_t fsk_n; //number of unique symbols
    float fsk_dev;
    pll_setting_t *freq_settings; //pointer to first element of array of PLL settings corresponding to the fsk deviation frequencies
    uint16_t tx_tmr_load;
    uint16_t tick_delay; //number of 32.768kHz cycles to wait in addition to one second after turning on si5351
    uint16_t frame_interval_sec; 
    uint16_t tx_time_sec;
    uint32_t base_freq; //starting frequency
    uint16_t packet_n; //number of symbols in a transmission
    uint8_t *packet; //stores symbols to send
    void (*encode_method)(uint8_t*, sensor_data_t*); //function pointer to an encode method that encodes the symbols into the pointer passed to it and pulls from sensor data struct
    bool enabled;
} fsk_packet_t;

static uint32_t get_unix_time(){
    return g_unix_time;
}

static void set_alarm1(uint32_t alarm_time){
    g_alarm1_time = alarm_time;
    g_alarm1_primed = true;
}

static void set_alarm2(uint32_t alarm_time){
    g_alarm2_time = alarm_time;
    g_alarm2_primed = true;
}

static bool alarm1_triggered(){
    if ((g_unix_time >= g_alarm1_time) && g_alarm1_primed){
        g_alarm1_primed = false;
        return true;
    } else {
        return false;
    }
}

static bool alarm2_triggered(){
    if ((g_unix_time >= g_alarm2_time) && g_alarm2_primed){
        g_alarm2_primed = false;
        return true;
    } else {
        return false;
    }
}

static void enable_tx_tmr(bool enabled){
    if (enabled){
        DL_TimerG_startCounter(TX_TIM_INST);
    } else {
        DL_TimerG_stopCounter(TX_TIM_INST);
    }
}

static void set_tx_tmr(uint16_t load_value){
    enable_tx_tmr(false);
    DL_TimerG_setLoadValue(TX_TIM_INST, load_value);
    TX_TIM_INST->COUNTERREGS.CTR = load_value; //down counting, so we do this
    enable_tx_tmr(true);
}

void tx_encode_wspr_base(uint8_t *packet_out, sensor_data_t *sensors);

void tx_encode_wspr_telem(uint8_t *packet_out, sensor_data_t *sensors);

void tx_encode_js8_part1(uint8_t *packet_out, sensor_data_t *sensors);

void tx_encode_js8_part2(uint8_t *packet_out, sensor_data_t *sensors);

void init_fsk_packet(fsk_packet_t *fsk_packet);

void reset_fsk_packet(fsk_packet_t *fsk_packet);

void reset_tx_state(tx_state_t *tx_state);

void tx_sm_execute(tx_state_t *tx_state, fsk_packet_t **fsk_packets, sensor_data_t *sensors, pwr_state_t *pwr_state);






#endif