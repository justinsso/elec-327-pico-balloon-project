#ifndef WSPR_H
#define WSPR_H

#include "stdint.h"
#include "string.h"
#include "ctype.h"
#include "stdbool.h"

#define WSPR_SYMBOL_COUNT                   162
#define WSPR_BIT_COUNT                      162
  
void wspr_encode(const char * call, const char * loc, const int8_t dbm, uint8_t * symbols);

void pad_callsign(char * call);

void wspr_message_prep(char * call, char * loc, int8_t dbm);

void wspr_bit_packing(uint8_t * c);

uint8_t wspr_code(char c);

void wspr_interleave(uint8_t * s);

void wspr_merge_sync_vector(uint8_t * g, uint8_t * symbols);

void convolve(uint8_t * c, uint8_t * s, uint8_t message_size, uint8_t bit_size);

void telemetry_msg_encode(char * msg_call, char * msg_loc, int8_t *msg_dbm, 
						  uint8_t channel, char * gridsquare, uint16_t altitude, 
						  int8_t temperature, uint16_t battery_mv, uint8_t speed, 
						  bool gps_valid, bool gps_sat);

#endif // WSPR_H
