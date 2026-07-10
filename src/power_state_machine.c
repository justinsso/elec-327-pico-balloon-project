#include "power_state_machine.h"

#define SUPERCAP_FARADS 5
#define MIN_TX_MV 2700
#define MIN_CAPACITY 100
#define TX_MA 30
#define TX_IDLE_MA 25

//thresholds
//values are somewhat random for the time being, will refine later
#define CRIT_SAVE_THRESH 2500
#define SAVE_CRIT_THRESH 2400
#define SAVE_NORMAL_THRESH 2600
#define NORMAL_SAVE_THRESH 2550

void change_profile(pwr_state_t *pwr_state, enum pwr_mode profile){
    pwr_state->pwr_profile = &power_profiles[profile];
    #ifdef PRINT_DEBUG
    switch (profile){
        case PWR_CRITICAL: 
            debug_puts("[pwr] switched power to PWR_CRITICAL\n");
            break;
        case PWR_SAVE: 
            debug_puts("[pwr] switched power to PWR_SAVE\n");
            break;
        case PWR_NORMAL: 
            debug_puts("[pwr] switched power to PWR_NORMAL\n");
            break;
    }
    #endif
}

void power_sm_execute(pwr_state_t *pwr_state, uint16_t sol_mv, uint16_t cap_mv, uint16_t vmcu_mv){
    pwr_state->mas_remaining = (SUPERCAP_FARADS * (cap_mv - MIN_TX_MV))-MIN_CAPACITY;

    //right now, we won't decide whether we're in the charging stage. Instead charging will be done passively
    //determine power state using voltage
    //maybe go through the whole tree if the voltage starts low?
    enum pwr_mode curr_mode = pwr_state->pwr_profile->profile;
    switch (curr_mode){
        case PWR_CRITICAL:
            if (cap_mv > CRIT_SAVE_THRESH) pwr_state->pwr_profile = &power_profiles[PWR_SAVE];
            break;
        case PWR_SAVE:
            if (cap_mv < SAVE_CRIT_THRESH) pwr_state->pwr_profile = &power_profiles[PWR_CRITICAL];
            if (cap_mv > SAVE_NORMAL_THRESH) pwr_state->pwr_profile = &power_profiles[PWR_NORMAL];
            break;
        case PWR_NORMAL:
            if (cap_mv < NORMAL_SAVE_THRESH) pwr_state->pwr_profile = &power_profiles[PWR_SAVE];
            break;
    }

    //in future, determine if charging
    //charging will override all other profles but this may change to make the system more flexible
    set_pwr_profile(pwr_state);
}

//power policy processor for transmission determines if the current packet should be transmitted based on current power level
bool power_policy_tx(pwr_state_t *pwr_state, fsk_packet_t *packet, tx_state_t *tx_state){
    //right now this is very simple. There could be more complexity in the future or maybe not
    //currently just follows a greedy algorithm
    int tx_mAs = packet->tx_time_sec * TX_MA + TX_IDLE_MA;
    if ((tx_mAs > pwr_state->mas_remaining)) {
        return true;
    } else {
        return false;
    }
}

bool power_ok(pwr_state_t *pwr_state){
    return pwr_state->pwr_profile->enable_transmission;
}