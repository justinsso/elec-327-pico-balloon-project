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
    int32_t mas = SUPERCAP_FARADS * ((int32_t)cap_mv - MIN_TX_MV) - MIN_CAPACITY;
    pwr_state->mas_remaining = (mas > 0) ? (uint32_t)mas : 0;

    //TODO: should boost mode turn off vmcu sensing or should that always be turned off
    //should a power state change reset the transmission timer? (probably doesn't matter much for long term usage though)
    //passive charging is determined by whenever the solar voltage exceeds the capacitor voltage
    //boosting is activated when the solar voltage passes is mppt voltage (and is higher than the capacitor voltage) plus a margin and is below a certain other margin
    //boosting mode turns off normal power mode determination and turns on faster ADC sampling (at 1024Hz or less)
    //instead of running the profile switch logic power_sm_execute runs the mppt control loop
    //boost pwm starts at a low duty cycle and runs the control loop to drive the solar voltage down to the point
    //where Vmpp is reached. It then aims to keep it at regulation until a upper boost threshold is reached
    //boost mode doesn't turn on again until it reches below a certain voltage
    // pwr_state->charging = (sol_mv>cap_mv);
    // pwr_state->boosting = (pwr_state->charging && sol_mv>BOOST_VOLTAGE_THRESHOLD);
    
    //right now, we won't decide whether we're in the charging stage. Instead charging will be done passively
    //determine power state using voltage
    //maybe go through the whole tree if the voltage starts low?
    enum pwr_mode curr_mode = pwr_state->pwr_profile->profile;
    enum pwr_mode candidate = curr_mode;
    switch (curr_mode){
        case PWR_CRITICAL:
            if (cap_mv > CRIT_SAVE_THRESH) candidate = PWR_SAVE;
            break;
        case PWR_SAVE:
            if (cap_mv < SAVE_CRIT_THRESH) candidate = PWR_CRITICAL;
            if (cap_mv > SAVE_NORMAL_THRESH) candidate = PWR_NORMAL;
            break;
        case PWR_NORMAL:
            if (cap_mv < NORMAL_SAVE_THRESH) candidate = PWR_SAVE;
            break;
    }
    if (candidate == pwr_state->prof_candidate){
        pwr_state->candidate_ctr++;
    } else {
        pwr_state->candidate_ctr = 0;
        pwr_state->prof_candidate = candidate;
    }
    if ((pwr_state->candidate_ctr > GLITCH_VOTE_THRESHOLD) && pwr_state->prof_candidate != curr_mode){
        pwr_state->candidate_ctr = 0;
        change_profile(pwr_state, pwr_state->prof_candidate);
        set_pwr_profile(pwr_state);
    }

    //in future, determine if charging
    //charging will override all other profles but this may change to make the system more flexible
}

void set_sleep_mode(enum sleep_mode sleep_profile){
    switch (sleep_profile){
        case SLEEP_STANDBY:
            DL_SYSCTL_setPowerPolicySTANDBY1();
            break;
        case SLEEP_STOP:
            DL_SYSCTL_setPowerPolicySTOP0();
            break;
        case SLEEP_SLEEP:
            DL_SYSCTL_setPowerPolicyRUN0SLEEP0();
            break;
    }
}

void set_rtc_period(enum rtc_period period){
    switch (period){
        case RTC_1HZ: {
            DL_RTC_disableInterrupt(RTC, DL_RTC_INTERRUPT_PRESCALER0);
            DL_RTC_setPeriodicAlarm1(RTC, DL_RTC_PRESCALER1_DIVIDE_128);
            g_rtc_ticks_per_second = 1;
            DL_RTC_enableInterrupt(RTC, DL_RTC_INTERRUPT_PRESCALER1);
            break;
        }
        case RTC_1024HZ: {
            DL_RTC_disableInterrupt(RTC, DL_RTC_INTERRUPT_PRESCALER1);
            DL_RTC_setPeriodicAlarm0(RTC, DL_RTC_PRESCALER0_DIVIDE_32);
            g_rtc_ticks_per_second = 1024;
            DL_RTC_enableInterrupt(RTC, DL_RTC_INTERRUPT_PRESCALER0);
            break;
        }
    }
}

void set_pwr_profile(pwr_state_t *pwr_state){
    if (pwr_state->pwr_profile_override) return; //should this function return anything?
    
    enum sleep_mode sleep_profile = pwr_state->pwr_profile->default_sleep;
    set_sleep_mode(sleep_profile);

    enum rtc_period period = pwr_state->pwr_profile->wake_interval;
    set_rtc_period(period);
}

//power policy processor for transmission determines if the current packet should be transmitted based on current power level
bool power_policy_tx(pwr_state_t *pwr_state, fsk_packet_t *packet, tx_state_t *tx_state){
    #ifdef ALWAYS_TX
    return pwr_state->pwr_profile->enable_transmission;
    #endif
    //right now this is very simple. There could be more complexity in the future or maybe not
    //currently just follows a greedy algorithm
    int tx_mAs = packet->tx_time_sec * TX_MA + TX_IDLE_MA;
    debug_printf("[pwr] Estimated Tx mAs: %d\r\n", tx_mAs);
    debug_printf("[pwr] Estimated supercap mAs: %d\r\n", pwr_state->mas_remaining);
    return ((tx_mAs <= pwr_state->mas_remaining)&&pwr_state->pwr_profile->enable_transmission);
}

bool power_ok(pwr_state_t *pwr_state){
    return pwr_state->pwr_profile->enable_transmission;
}