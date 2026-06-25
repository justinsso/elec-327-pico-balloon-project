#ifndef TX_SM_H
#define TX_SM_H

#include "si5351lib.h"
#include "gps_parse.h"
#include "debug.h"
#include "ti_msp_dl_config.h"
#include "wspr.h"
#include <time.h>
#include <stdint.h>
#include <stdbool.h>

extern volatile uint32_t g_unix_time;
extern volatile uint32_t g_alarm_time;

typedef struct {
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

typedef struct {
    uint16_t packet_idx; //which packet is currently being sent
    uint16_t num_packets;
    bool tx_completed;
} tx_state_t;

typedef struct {
    uint16_t fsk_n; //number of unique symbols
    float fsk_dev;
    pll_setting_t *freq_settings;
    uint16_t tx_tmr_load;
    uint16_t frame_interval_sec; 
    uint32_t base_freq;
    uint16_t packet_n; //number of symbols in a transmission
    uint8_t *packet; //stores symbols to send
    void (*encode_method)(uint8_t*, sensor_data_t*); //function pointer to an encode method that encodes the symbols into the pointer passed to it and pulls from sensor data struct
    bool enabled;
    uint16_t symbols_sent;
} fsk_packet_t;

static uint32_t get_unix_time(){
    return g_unix_time;
}

static void set_alarm_time(uint32_t alarm){
    g_alarm_time = alarm;
}

static void enable_tx_tmr(bool enabled){
    if (enabled){
        DL_TimerG_startCounter(TX_TIM_INST);
    } else {
        DL_TimerG_stopCounter(TX_TIM_INST);
    }
}

static void set_tx_tmr(uint16_t load_value){
    DL_TimerG_setLoadValue(TX_TIM_INST, load_value);
}

void tx_encode_wspr_base(uint8_t *packet_out, sensor_data_t *sensors);

void tx_encode_wspr_telem(uint8_t *packet_out, sensor_data_t *sensors);

void tx_encode_js8_part1(uint8_t *packet_out, sensor_data_t *sensors);

void tx_encode_js8_part2(uint8_t *packet_out, sensor_data_t *sensors);

void init_fsk_packet(fsk_packet_t *fsk_packet);

void reset_fsk_packet(fsk_packet_t *fsk_packet);

void tx_sm_execute(tx_state_t *tx_state, fsk_packet_t **fsk_packets);






#endif