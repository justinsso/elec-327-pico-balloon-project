#ifndef POWER_H
#define POWER_H

#define PRINT_DEBUG
#include "debug.h"
#include "ti_msp_dl_config.h"
#include "tx_state_machine.h"
#include <stdint.h>
#include <stdbool.h>

extern volatile uint32_t g_rtc_ticks_per_second;

//ordering assumes hierarchy from lowest power to highest power sleep mode
enum sleep_mode {
    SLEEP_STANDBY, //STANDBY1 on MSPM0 (CPU off, only RTC and timers enabled during sleep)
    SLEEP_STOP, //STOP0 on MSPM0 (Only PD0 peripherals active with clock limited to 4MHz), used when recieving GPS
    SLEEP_SLEEP, //SLEEP0 on MSPM0 (CPU off, but peripherals function at full clock)
};

enum rtc_period {
    RTC_1HZ,
    RTC_1024HZ,
};

enum pwr_mode {
    PWR_CRITICAL, //cannot transmit, only job is to wait for recharge and monitor
    PWR_SAVE, //power low, but can still transmit occassionally
    PWR_NORMAL, //1 second ADC read interval, handle transmission normally
};

struct fsk_packet_s;
typedef struct fsk_packet_s fsk_packet_t;

struct tx_state_s;
typedef struct tx_state_s tx_state_t;

//which wake interval, monitoring interval, and default sleep mode corresponds with which power mode
typedef struct power_profile_s {
    enum pwr_mode profile;
    enum rtc_period wake_interval;
    uint32_t mon_interval;
    enum sleep_mode default_sleep; //default since this can be raised (but not lowered) when doing tasks like reading GPS
    bool enable_transmission;
    uint32_t transmit_interval; //could add a fast group and a slow group, but that's a feature for later
} power_profile_t;

extern power_profile_t power_profiles[];

typedef struct pwr_state_s {
    uint32_t mas_remaining; //estimated useable supercapacitor capacity remaining
    bool charging;
    //power profile stuff
    power_profile_t *pwr_profile;
    bool pwr_profile_override; //whether power profile needs to be something other than the ideal profile as determined by the state machine
} pwr_state_t;

//main process reads adc variables and determines power state as well as whether it's in boost mode
//determine operation status (PWR_OK or PWR_LOW) based on VMCU, mAs (miliamp-seconds) remaining based on current supercap voltage, net current
//determine general power mode
void power_sm_execute(pwr_state_t *pwr_state, uint16_t sol_mv, uint16_t cap_mv, uint16_t vmcu_mv);

//void mppt_boost_run()

//power policy processor for transmission determines which packets should be enabled based on power level
bool power_policy_tx(pwr_state_t *pwr_state, fsk_packet_t *packet, tx_state_t *tx_state);

bool power_ok(pwr_state_t *pwr_state);

//state machine execute sets the power state variable, but this does the hardware function
static void set_pwr_profile(pwr_state_t *pwr_state){
    if (pwr_state->pwr_profile_override) return; //should this function return anything?
    
    enum sleep_mode sleep_profile = pwr_state->pwr_profile->default_sleep;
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

    enum rtc_period period = pwr_state->pwr_profile->wake_interval;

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

//add some helper functions for controlling PWM and changing sleep mode to use faster clocks
//these will likely be complex to implement since enabling requires changing the ADC to trigger on the edge of a timer
//probably also change to not read VMCU
//both channels take 10us to sample (combined) and 15us to convert (combined)
//probably only want to convert on some cycles since the frequency will likely be high
static void mppt_pwm_enable(bool enabled){
    return;
}

static void mppt_pwm_duty(uint16_t duty){
    return;
}

#endif