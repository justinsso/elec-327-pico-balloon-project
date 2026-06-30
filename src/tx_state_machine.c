#include "tx_state_machine.h"
// typedef struct {
//     uint16_t fsk_n; //number of unique symbols
//     float fsk_dev;
//     pll_setting_t *freq_settings;
//     uint16_t tone_change_tmr_reload;
//     uint16_t frame_interval_sec; 
//     uint32_t base_freq;
//     uint16_t packet_n; //number of symbols in a transmission
//     uint8_t *packet; //stores symbols to send
//     void (*encode_method)(uint8_t*, sensor_data_t); //function pointer to an encode method that encodes the symbols into the pointer passed to it and pulls from sensor data struct
//     bool enabled;
//     uint16_t symbols_sent;
// } fsk_packet_t;

void tx_encode_wspr_base(uint8_t *packet_out, sensor_data_t *sensors){
    //maybe put in gridsquare as a field of sensors
    char gridsquare[7];
    gps_fix_t *fix = sensors->gps_fix;
    gps_grid_square(fix->latitude_deg, fix->longitude_deg, gridsquare);
    wspr_encode("KI5ZHW", gridsquare, 10, packet_out);
}

void tx_encode_wspr_telem(uint8_t *packet_out, sensor_data_t *sensors){
    char msg_loc[7];
    char msg_call[13];
    int8_t msg_dbm;

    char gridsquare[7];
    gps_fix_t *fix = sensors->gps_fix;
    gps_grid_square(fix->latitude_deg, fix->longitude_deg, gridsquare);
    telemetry_msg_encode(msg_call, msg_loc, &msg_dbm, 1, gridsquare,
                        fix->altitude_m, sensors->temperature, sensors->main_mv,
                        fix->speed_knots, (fix->fix_quality>=1), (fix->satellites_tracked>=4));
    wspr_encode(msg_call, msg_loc, msg_dbm, packet_out);
}

void tx_encode_js8_part1(uint8_t *packet_out, sensor_data_t *sensors){
    return;
}

void tx_encode_js8_part2(uint8_t *packet_out, sensor_data_t *sensors){
    return;
}

void init_fsk_packet(fsk_packet_t *fsk_packet){
    for (int i = 0; i<fsk_packet->fsk_n; i++){
        double offset = i * fsk_packet->fsk_dev;
        pll_setting_t *setting = &fsk_packet->freq_settings[i];
        si5351_calc_settings(fsk_packet->base_freq + offset, &setting->a, &setting->b, &setting->c, &setting->d);
    }
}

void reset_fsk_packet(fsk_packet_t *fsk_packet){
    fsk_packet->symbols_sent=0;
}

//fsk_packet is a pointer to the beginning of an array of packet pointers
void tx_sm_execute(tx_state_t *tx_state, fsk_packet_t **fsk_packets){
    //first symbol needs to turn on transmitter power, init transmitter, turn on and load timer
    //last symbol needs to turn off transmitter and power, stop timer, and set alarm for next transmission, and increment to next non-disabled packet
    //all other symbols just require changing the frequency to the one associated with the curren symbol index
    fsk_packet_t *packet = fsk_packets[tx_state->packet_idx];
    if (packet->symbols_sent == 0){
        //turn on and load timer
        enable_tx_tmr(true);
        set_tx_tmr(packet->tx_tmr_load);
        //turn on transmitter power
        DL_GPIO_setPins(GPIOA, GPIO_SENS_VDD_PIN);
        DL_GPIO_clearPins(GPIOA, GPIO_TX_PWR_EN_PIN);
        //initialize transmitter
        int ret = 0;
        ret = radio_init();
        debug_printf("[diag] Si5351 I2C returned %d \r\n", ret);
        //send first symbol
        uint8_t sym_idx = packet->packet[packet->symbols_sent];
        pll_setting_t *setting = &packet->freq_settings[sym_idx];
        radio_change_freq(setting->a, setting->b, setting->c, setting->d);
        radio_start_output();
        packet->symbols_sent++;
        debug_puts("[diag] First symbol sent\n");
    } else if (packet->symbols_sent == packet->packet_n){
        //turn off transmitter
        radio_stop_output();
        DL_GPIO_clearPins(GPIOA, GPIO_SENS_VDD_PIN);
        DL_GPIO_setPins(GPIOA, GPIO_TX_PWR_EN_PIN);
        //stop timer
        enable_tx_tmr(false);
        //increment to next packet
        if (tx_state->packet_idx >= tx_state->num_packets - 1){
            tx_state->tx_completed=true;
        } else {
            uint16_t next_idx = tx_state->packet_idx+1;
            fsk_packet_t *next_packet = fsk_packets[next_idx];
            while (next_packet->enabled==false){
                next_idx++;
                next_packet = fsk_packets[next_idx];
            }
            tx_state->packet_idx = next_idx;
            reset_fsk_packet(packet);
        }
        debug_puts("[diag] Radio turned off\n");

        //set alarm for next transmission
        if (!tx_state->tx_completed){
            debug_puts("[diag] Setting alarm for next packet\n");
            fsk_packet_t *next_packet = fsk_packets[tx_state->packet_idx];
            uint32_t unix_time = get_unix_time();
            uint32_t r = next_packet->frame_interval_sec - (unix_time % next_packet->frame_interval_sec); //seconds until valid transmission window for next frame
            set_alarm_time(unix_time+r);
        }

    } else {
        uint8_t sym_idx = packet->packet[packet->symbols_sent];
        pll_setting_t *setting = &packet->freq_settings[sym_idx];
        radio_change_freq(setting->a, setting->b, setting->c, setting->d);
        radio_start_output();
        debug_printf("[diag] symbol idx: %d sent\n", packet->symbols_sent);
        packet->symbols_sent++;
    }
}