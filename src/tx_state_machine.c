#include "tx_state_machine.h"
#include "i2cutil.h"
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

void tx_encode_wspr_20m(tx_state_t *tx_state, uint8_t *packet_out, sensor_data_t *sensors){
    //maybe put in gridsquare as a field of sensors
    char gridsquare[7];
    gps_fix_t *fix = sensors->gps_fix;
    gps_grid_square(fix->latitude_deg, fix->longitude_deg, gridsquare);
    wspr_encode(CALLSIGN, gridsquare, 10, packet_out);
}

void tx_encode_wspr_telem(tx_state_t *tx_state, uint8_t *packet_out, sensor_data_t *sensors){
    char msg_loc[7];
    char msg_call[13];
    int8_t msg_dbm;

    char gridsquare[7];
    gps_fix_t *fix = sensors->gps_fix;
    gps_grid_square(fix->latitude_deg, fix->longitude_deg, gridsquare);
    telemetry_msg_encode(msg_call, msg_loc, &msg_dbm, 28, gridsquare,
                        fix->altitude_m, (sensors->temperature/100), sensors->main_mv,
                        fix->speed_knots, (fix->fix_quality>=1), (fix->satellites_tracked>=4));
    wspr_encode(msg_call, msg_loc, msg_dbm, packet_out);
}


// void tx_encode_js8(tx_state_t *tx_state, uint8_t *packet_out, sensor_data_t *sensors){
//     //since JS8 encoding can generate multiple frames, we will need to modify the tx state
//     //this likely will take some re-architecturing

//     //whenever this is called for the first time, miniJS8_buildFrames is called to construct the frames from text
//     return;
// }

void init_fsk_packet(fsk_packet_t *fsk_packet){
    for (int i = 0; i<fsk_packet->fsk_n; i++){
        double offset = i * fsk_packet->fsk_dev;
        pll_setting_t *setting = &fsk_packet->freq_settings[i];
        si5351_calc_settings(fsk_packet->base_freq + offset, &setting->a, &setting->b, &setting->c, &setting->d);
    }
}

void reset_fsk_packet(fsk_packet_t *fsk_packet){
    return; //may deprecate
}

void reset_tx_state(tx_state_t *tx_state){
    
    tx_state->packet_idx = 0;
    tx_state->tx_completed = false;
    tx_state->tx_fail = false;

    tx_state->si5351_on = false;
    tx_state->symbols_sent = 0;
}

void send_symbol(tx_state_t *tx_state, fsk_packet_t *packet){
    uint8_t sym_idx = packet->packet[tx_state->symbols_sent];
    pll_setting_t *setting = &packet->freq_settings[sym_idx];
    radio_change_freq(setting->a, setting->b, setting->c, setting->d);
    tx_state->symbols_sent++;
    debug_printf("[diag] Symbol %d sent with index %d/%d\r\n", sym_idx, tx_state->symbols_sent, packet->packet_n);
    // double fout_real = (24000000*(setting->a+(double)setting->b/(setting->c))/(double)setting->d);
    // debug_printf("[diag] Output frequency: %f\r\n", fout_real);
}

void end_current_packet(tx_state_t *tx_state, fsk_packet_t **fsk_packets){
    tx_state->si5351_on = false;
    tx_state->symbols_sent = 0;
    fsk_packet_t *packet = fsk_packets[tx_state->packet_idx];
    uint32_t future_unix_time = tx_state->start_time + packet->tx_time_sec;
    tx_state->packet_idx++;

    if (tx_state->packet_idx == tx_state->num_packets) {
        reset_tx_state(tx_state);
        tx_state->tx_completed = true;
        debug_puts("[diag] Full transmission completed\n");
    } else {
        fsk_packet_t *next_packet = fsk_packets[tx_state->packet_idx];
        uint32_t r = next_packet->frame_interval_sec - (future_unix_time % next_packet->frame_interval_sec); //seconds until valid transmission window for next frame
        set_alarm1(future_unix_time+r-1);
    }
}

//fsk_packet is a pointer to the beginning of an array of packet pointers
void tx_sm_execute(tx_state_t *tx_state, fsk_packet_t **fsk_packets, sensor_data_t *sensors, pwr_state_t *pwr_state){
    fsk_packet_t *packet = fsk_packets[tx_state->packet_idx];
    if (tx_state->symbols_sent == 0){
        if (!tx_state->si5351_on){ //if just turning si5351 on, this only fires when waking up from alarm
            tx_state->start_time = get_unix_time();
            if (power_policy_tx(pwr_state, packet, tx_state)){
                debug_puts("[diag] warming TX up...\n");
                //turn on and load timer
                set_tx_tmr(packet->tick_delay + LFCLK_HZ); //add extra second
                enable_tx_tmr(true);
                //encode packet
                packet->encode_method(tx_state, packet->packet, sensors);
                //turn on transmitter power
                enable_i2c_subsystem();
                tx_state->si5351_on = true;
                return;
            } else {
                //we can't transmit now with current power level, so try again later
                debug_puts("[diag] power too low to transmit current packet\n");
                end_current_packet(tx_state, fsk_packets);
                return;
            }
        } else {
            debug_puts("[diag] initializing TX\n");
            set_tx_tmr(packet->tx_tmr_load);
            enable_tx_tmr(true); //
            //now that TX is warmed up, we need to send the first symbol
            if (radio_init()<0){
                debug_puts("[diag] Si5351 init failed\n");
                debug_puts("[diag] skipping transmission due to failure\n");
                enable_tx_tmr(false);
                end_current_packet(tx_state, fsk_packets);
                return;
            } else {
                debug_puts("[diag] Si5351 init successful\n");
            }
            send_symbol(tx_state, packet);
            radio_start_output();
            return;
        }
    } else if (tx_state->symbols_sent == packet->packet_n){
        debug_puts("[diag] End of packet reached\n");
        //turn off transmitter
        radio_stop_output();
        disable_i2c_subsystem();
        enable_tx_tmr(false);
        debug_puts("[diag] Radio turned off\n");

        end_current_packet(tx_state, fsk_packets);
        return;
    } else {
        send_symbol(tx_state, packet);
        return;
    }
}