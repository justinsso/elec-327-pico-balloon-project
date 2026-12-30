//Majority of code from JTencode by etherkit licensed under GPL v3


#include "wspr.h"

static char callsign[12];
static char locator[7];
static int8_t power;

const uint8_t VALID_DBM_SIZE = 28;
const int8_t valid_dbm[] =
{-30, -27, -23, -20, -17, -13, -10, -7, -3, 
	0, 3, 7, 10, 13, 17, 20, 23, 27, 30, 33, 37, 40,
	43, 47, 50, 53, 57, 60};

/*
 * wspr_encode(const char * call, const char * loc, const uint8_t dbm, uint8_t * symbols)
 *
 * Takes a callsign, grid locator, and power level and returns a WSPR symbol
 * table for a Type 1, 2, or 3 message.
 *
 * call - Callsign (12 characters maximum).
 * loc - Maidenhead grid locator (6 characters maximum).
 * dbm - Output power in dBm.
 * symbols - Array of channel symbols to transmit returned by the method.
 *  Ensure that you pass a uint8_t array of at least size WSPR_SYMBOL_COUNT to the method.
 *
 */
void wspr_encode(const char * call, const char * loc, const int8_t dbm, uint8_t * symbols)
{
  char call_[13];
  char loc_[7];
  uint8_t dbm_ = dbm;
  strcpy(call_, call);
  strcpy(loc_, loc);

  // Ensure that the message text conforms to standards
  // --------------------------------------------------
  wspr_message_prep(call_, loc_, dbm_);

  // Bit packing
  // -----------
  uint8_t c[11] = {0};
  wspr_bit_packing(c);

  // Convolutional Encoding
  // ---------------------
  uint8_t s[WSPR_SYMBOL_COUNT];
  convolve(c, s, 11, WSPR_BIT_COUNT);

  // Interleaving
  // ------------
  wspr_interleave(s);

  // Merge with sync vector
  // ----------------------
  wspr_merge_sync_vector(s, symbols);
}

void pad_callsign(char * call) {
    int len = strlen(call);
    // Pad the string with spaces until it is 6 characters long
    while (len < 6) {
        call[len++] = ' ';
    }
    call[6] = '\0';
}

void wspr_message_prep(char * call, char * loc, int8_t dbm)
{
  // Callsign validation and padding
  // -------------------------------
	
	// Ensure that the only allowed characters are digits, uppercase letters, slash, and angle brackets
	uint8_t i;
  for(i = 0; i < 12; i++)
	{
		if(call[i] != '/' && call[i] != '<' && call[i] != '>')
		{
			call[i] = toupper(call[i]);
			if(!(isdigit(call[i]) || isupper(call[i])))
			{
				call[i] = ' ';
			}
		}
	}
  call[12] = 0;

  strncpy(callsign, call, 12);

	// Grid locator validation
  if(strlen(loc) == 4 || strlen(loc) == 6)
	{
		for(i = 0; i <= 1; i++)
		{
			loc[i] = toupper(loc[i]);
			if((loc[i] < 'A' || loc[i] > 'R'))
			{
				strncpy(loc, "AA00AA", 7);
			}
		}
		for(i = 2; i <= 3; i++)
		{
			if(!(isdigit(loc[i])))
			{
				strncpy(loc, "AA00AA", 7);
			}
		}
	}
	else
	{
		strncpy(loc, "AA00AA", 7);
	}

	if(strlen(loc) == 6)
	{
		for(i = 4; i <= 5; i++)
		{
			loc[i] = toupper(loc[i]);
			if((loc[i] < 'A' || loc[i] > 'X'))
			{
				strncpy(loc, "AA00AA", 7);
			}
		}
	}

  strncpy(locator, loc, 7);

	// Power level validation
	// Only certain increments are allowed
	if(dbm > 60)
	{
		dbm = 60;
	}
  for(i = 0; i < VALID_DBM_SIZE; i++)
  {
    if(dbm == valid_dbm[i])
    {
      power = dbm;
    }
  }
  // If we got this far, we have an invalid power level, so we'll round down
  for(i = 1; i < VALID_DBM_SIZE; i++)
  {
    if(dbm < valid_dbm[i] && dbm >= valid_dbm[i - 1])
    {
      power = valid_dbm[i - 1];
    }
  }
}

void wspr_bit_packing(uint8_t * c)
{
	
uint32_t n = 0, m = 0;

  // Determine if type 1, 2 or 3 message
	char* slash_avail = strchr(callsign, (int)'/');
	
	if(slash_avail == (void *)0){
		// Type 1 message
		pad_callsign(callsign);
		n = wspr_code(callsign[0]);
		n = n * 36 + wspr_code(callsign[1]);
		n = n * 10 + wspr_code(callsign[2]);
		n = n * 27 + (wspr_code(callsign[3]) - 10);
		n = n * 27 + (wspr_code(callsign[4]) - 10);
		n = n * 27 + (wspr_code(callsign[5]) - 10);
		
		m = ((179 - 10 * (locator[0] - 'A') - (locator[2] - '0')) * 180) + 
			(10 * (locator[1] - 'A')) + (locator[3] - '0');
		m = (m * 128) + power + 64;
	}

  // Callsign is 28 bits, locator/power is 22 bits.
	// A little less work to start with the least-significant bits
	c[3] = (uint8_t)((n & 0x0f) << 4);
	n = n >> 4;
	c[2] = (uint8_t)(n & 0xff);
	n = n >> 8;
	c[1] = (uint8_t)(n & 0xff);
	n = n >> 8;
	c[0] = (uint8_t)(n & 0xff);

	c[6] = (uint8_t)((m & 0x03) << 6);
	m = m >> 2;
	c[5] = (uint8_t)(m & 0xff);
	m = m >> 8;
	c[4] = (uint8_t)(m & 0xff);
	m = m >> 8;
	c[3] |= (uint8_t)(m & 0x0f);
	c[7] = 0;
	c[8] = 0;
	c[9] = 0;
	c[10] = 0;
}

uint8_t wspr_code(char c)
{
  // Validate the input then return the proper integer code.
  // Change character to a space if the char is not allowed.

  if(isdigit(c))
	{
		return (uint8_t)(c - 48);
	}
	else if(c == ' ')
	{
		return 36;
	}
	else if(c >= 'A' && c <= 'Z')
	{
		return (uint8_t)(c - 55);
	}
	else
	{
		return 36;
	}
}

void wspr_interleave(uint8_t * s)
{
  uint8_t d[WSPR_BIT_COUNT];
	uint8_t rev, index_temp, i, j, k;

	i = 0;

	for(j = 0; j < 255; j++)
	{
		// Bit reverse the index
		index_temp = j;
		rev = 0;

		for(k = 0; k < 8; k++)
		{
			if(index_temp & 0x01)
			{
				rev = rev | (1 << (7 - k));
			}
			index_temp = index_temp >> 1;
		}

		if(rev < WSPR_BIT_COUNT)
		{
			d[rev] = s[i];
			i++;
		}

		if(i >= WSPR_BIT_COUNT)
		{
			break;
		}
	}

  memcpy(s, d, WSPR_BIT_COUNT);
}

void wspr_merge_sync_vector(uint8_t * g, uint8_t * symbols)
{
  uint8_t i;
  const uint8_t sync_vector[WSPR_SYMBOL_COUNT] =
	{1, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0, 0, 0, 1, 0, 0,
	 1, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0,
	 0, 0, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 0, 1, 1, 0, 1,
	 0, 0, 0, 0, 1, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0,
	 1, 1, 0, 0, 0, 1, 1, 0, 1, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1,
	 0, 0, 1, 0, 0, 1, 1, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 0, 1,
	 1, 1, 0, 0, 0, 0, 0, 1, 0, 1, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0,
	 1, 1, 0, 1, 0, 1, 1, 0, 0, 0, 1, 1, 0, 0, 0};

	for(i = 0; i < WSPR_SYMBOL_COUNT; i++)
	{
		symbols[i] = sync_vector[i] + (2 * g[i]);
	}
}

void convolve(uint8_t * c, uint8_t * s, uint8_t message_size, uint8_t bit_size)
{
  uint32_t reg_0 = 0;
  uint32_t reg_1 = 0;
  uint32_t reg_temp = 0;
  uint8_t input_bit, parity_bit;
  uint8_t bit_count = 0;
  uint8_t i, j, k;

  for(i = 0; i < message_size; i++)
  {
    for(j = 0; j < 8; j++)
    {
      // Set input bit according the MSB of current element
      input_bit = (((c[i] << j) & 0x80) == 0x80) ? 1 : 0;

      // Shift both registers and put in the new input bit
      reg_0 = reg_0 << 1;
      reg_1 = reg_1 << 1;
      reg_0 |= (uint32_t)input_bit;
      reg_1 |= (uint32_t)input_bit;

      // AND Register 0 with feedback taps, calculate parity
      reg_temp = reg_0 & 0xf2d05351;
      parity_bit = 0;
      for(k = 0; k < 32; k++)
      {
        parity_bit = parity_bit ^ (reg_temp & 0x01);
        reg_temp = reg_temp >> 1;
      }
      s[bit_count] = parity_bit;
      bit_count++;

      // AND Register 1 with feedback taps, calculate parity
      reg_temp = reg_1 & 0xe4613c47;
      parity_bit = 0;
      for(k = 0; k < 32; k++)
      {
        parity_bit = parity_bit ^ (reg_temp & 0x01);
        reg_temp = reg_temp >> 1;
      }
      s[bit_count] = parity_bit;
      bit_count++;
      if(bit_count >= bit_size)
      {
        break;
      }
    }
  }
}

int32_t constrain(int32_t x, int32_t min, int32_t max){
	if (x>max) return max;
	if (x<min) return min;
	return x;
}

int32_t map(int32_t x, int32_t in_min, int32_t in_max, int32_t out_min, int32_t out_max) {
  return constrain((x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min, out_min, out_max);
}



//channel: 0-19 channel number to be encoded into the callsign
//gridsquare: complete 6-character grid square but will only take subsquare
//altitude: altitude from 0-21,340 m
//temperature: temperature from -50 to +39C
//battery: voltage in millivolts from 1800mV to 5000mV (0.08v per step)
//speed: speed from 0 to 82 knots
//gps_valid: gps data validity status bit
//gps_sat: whether gps has sufficient satellites
void telemetry_msg_encode(char * msg_call, char * msg_loc, int8_t *msg_dbm, 
						  uint8_t channel, char * gridsquare, uint16_t altitude, 
						  int8_t temperature, uint16_t battery_mv, uint8_t speed, 
						  bool gps_valid, bool gps_sat){
	//first convert to numbers in proper ranges
	channel = constrain(channel, 0, 19);
	uint16_t num_gridsquare = constrain((tolower(gridsquare[4])-'a')*24+(tolower(gridsquare[5])-'a'), 0, 576);
	uint16_t num_altitude = map(altitude, 0, 21340, 0, 1067);
	uint8_t num_temperature = map(temperature, -50, 39, 0, 89);
	uint8_t num_battery = map(battery_mv, 2700, 5000, 0, 39);
	uint8_t num_speed = map(speed, 0, 82, 0, 41);
	uint8_t num_gps_valid = gps_valid ? 1:0;
	uint8_t num_gps_sat = gps_sat ? 1:0;

	//encode into numbers
	uint32_t num_encode_callsign = (num_gridsquare*1068) + num_altitude;
	uint32_t num_encode_gridsquare_power = num_gps_sat + 2*(num_gps_valid + 
										   2*(num_speed + 42 * (num_battery + 
										   40 * num_temperature)));
	
	//split apart into mixed-base
	if (channel>=20){
		msg_call[0] = 'Q';
		msg_call[2] = '0' + (channel-20);
	} else if (channel>=10){
		msg_call[0] = '1';
		msg_call[2] = '0' + (channel-10);
	} else {
		msg_call[0] = '0';
		msg_call[2] = '0' + channel;
	}
	//callsign is 36, 26, 26, 26, 26
	uint32_t run_div = num_encode_callsign;
	msg_call[5] = 'A'+run_div%26;
	run_div = run_div/26;
	msg_call[4] = 'A'+run_div%26;
	run_div = run_div/26;
	msg_call[3] = 'A'+run_div%26;
	run_div = run_div/36;
	msg_call[1] = 'A'+run_div;


	run_div = num_encode_gridsquare_power;
	*msg_dbm = valid_dbm[run_div%19];
	run_div /= 19;
	msg_loc[3] = '0'+(run_div%10);
	run_div /= 10;
	msg_loc[2] = '0'+(run_div%10);
	run_div /= 10;
	msg_loc[1] = '0'+(run_div%18);
	run_div /= 18;
	msg_loc[0] = '0'+(run_div);
}