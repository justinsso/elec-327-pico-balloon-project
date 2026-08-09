//#define PRINT_DEBUG //comment out to disable debug messages (debug messages cost some time and power)
#define BLINK_DEBUG //whether to use debug led blinks to communicate state
//#define PRINT_ALARM
#define ALWAYS_TX

#define TRANSMISSION_WINDOW_EARLY_THRESHOLD (10*60) //
#define TRANSMISSION_PREPARE_TIME 120
#define OVERRIDE_TX_EARLY_CHECK

/* State machine parameters*/
#define STARTUP_TIME 5 //time from initial power to first GPS aqcuisition (in seconds)
#define NORMAL_MON_INTERVAL 1

/* GPS macros */
//#define GPS_OVERRIDE_FIX //overrides finding GPS fix process for debug
#define GPS_TIMEOUT 60

/* Power stuff */
#define GLITCH_VOTE_THRESHOLD 5 //number of consecutive times a new power state has to be read consistently in order to cause a transition

/* Transmission stuff */
#define CALLSIGN "KI5ZHW"