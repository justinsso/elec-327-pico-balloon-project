#ifndef I2C_UTIL_H
#define I2C_UTIL_H

#include "ti_msp_dl_config.h"


//why bitbanged I2C? Using hardware I2C usually requires busy-waiting anyways. 
//There is the possibility of implementing a queue for an interrupt-based system that queues i2c operations and 
//performs them before returning to an interrupt that writes the data to the correct location.
//but the power savings are miniscule compared to the code complexity required for that system
//Having to wait through hardware locks when the I2C module is in an unknown state can lead to bugs, whereas bitbanged I2C is constant-time and always returns

/*
	Copyright 2012-2025 <>< Charles Lohr
	This file may be used for any purposes (commercial or private) just please
	leave this copyright notice in there	somewhere.  You may cross license
	this as MIT or NewBSD.

	Now, generic I2C library for any GPIO-based system.

	Include this in your .c file only!!!
	Include it after the following are defined:

	I2CDELAY_FUNC -> If you wish to override the internal delay functions.
	I2CSPEEDBASE -> define speed base multiplier 1 = normal, 10 = slow, .1 =
		fast; failure to define this will result in the clock being as fast as
		possible. I2CNEEDGETBYTE -> Do we need to be able to read data?

	I2CPREFIX   -> #define to be the prefix, i.e. BOB will cause BOBConfigI2C
		to be generated.
	I2CCODE -> decorate functions with this, otherwise assume it's static.

	NOTE: You must initially configure the port to be outputs on both DSDA
		and DSCL and set them both to be driven high.
*/
/* Example:

	#define DELAY1 Delay_Us(1);
	#define DELAY2 Delay_Us(2);
	#define DSCL_IHIGH  { funPinMode( PIN_SCL, GPIO_CFGLR_IN_PUPD ); funDigitalWrite( PIN_SCL, 1 ); } 
	#define DSDA_IHIGH  { funPinMode( PIN_SDA, GPIO_CFGLR_IN_PUPD ); funDigitalWrite( PIN_SDA, 1 ); } 
	#define DSDA_INPUT  { funPinMode( PIN_SDA, GPIO_CFGLR_IN_PUPD ); funDigitalWrite( PIN_SDA, 1 ); } 
	#define DSCL_OUTPUT { funDigitalWrite( PIN_SCL, 0 ); funPinMode( PIN_SCL, GPIO_CFGLR_OUT_2Mhz_PP );  } 
	#define DSDA_OUTPUT { funDigitalWrite( PIN_SDA, 0 ); funPinMode( PIN_SDA, GPIO_CFGLR_OUT_2Mhz_PP );  } 
	#define READ_DSDA    funDigitalRead( PIN_SDA )
	#define I2CNEEDGETBYTE 1
	#define I2CNEEDSCAN    1

	#include "static_i2c.h"

	...
*/

#define PIN_SCL 17
#define PIN_SDA 18

#define DELAY1 delay_cycles(128); //50kHz speed
#define DELAY2 delay_cycles(256);
#define DSCL_IHIGH  {DL_GPIO_setPins(GPIOA, 1<<PIN_SCL);} 
#define DSDA_IHIGH  {DL_GPIO_setPins(GPIOA, 1<<PIN_SDA);} 
#define DSDA_INPUT  {DL_GPIO_setPins(GPIOA, 1<<PIN_SDA);} //don't know if this needs more
#define DSCL_OUTPUT {DL_GPIO_clearPins(GPIOA, 1<<PIN_SCL);} 
#define DSDA_OUTPUT {DL_GPIO_clearPins(GPIOA, 1<<PIN_SDA);} 
#define READ_DSDA   ((GPIOA->DIN31_0>>PIN_SDA)&0b1)
#define READ_DSCL   ((GPIOA->DIN31_0>>PIN_SCL)&0b1)
#define I2CNEEDGETBYTE 1
#define I2CPREFIX i2c_



#ifndef I2CPREFIX
    #define I2CPREFIX
#endif

#ifndef I2CCODE
    #define I2CCODE static
#endif

#ifndef I2CFNCOLLAPSE
    #define INTI2CFNCOLLAPSE(PFX, name) PFX##name
    #define I2CFNCOLLAPSE(PFX, name)    INTI2CFNCOLLAPSE(PFX, name)
#endif

#ifndef I2CNEEDGETBYTE
    #define I2CNEEDGETBYTE 1
#endif

#ifndef DSCL_IHIGH
    #define DSCL_IHIGH DSCL_INPUT
#endif

#ifndef DSDA_IHIGH
    #define DSDA_IHIGH DSDA_INPUT
#endif

I2CCODE void I2CFNCOLLAPSE(I2CPREFIX, ConfigI2C)()
{
	DSDA_IHIGH
	DSCL_IHIGH
}

I2CCODE void I2CFNCOLLAPSE(I2CPREFIX, SendStart)()
{
	DELAY1
	DSCL_IHIGH
	DELAY1
	DSDA_OUTPUT
	DELAY1
	DSCL_OUTPUT
	DELAY1
}

I2CCODE void I2CFNCOLLAPSE(I2CPREFIX, SendStop)()
{
	DELAY1
	DSDA_OUTPUT
	DELAY1
	DSCL_IHIGH
	DELAY1
	DSDA_IHIGH
	DELAY1
}

// Return nonzero on failure.
I2CCODE unsigned char I2CFNCOLLAPSE(I2CPREFIX, SendByte)(unsigned char data)
{
    unsigned int i;
    // Assume we are in a started state (DSCL = 0 & DSDA = 0)

    for (i = 0; i < 8; i++)
    {
        DELAY1
        if (data & 0x80)
        {
            DSDA_IHIGH
        }
        else
        {
            DSDA_OUTPUT
        }
        data <<= 1;
        DELAY2
        DSCL_IHIGH;
        uint32_t timeout = 512;
        while (!READ_DSCL && timeout--) { /* wait for slave to release clock */ }
        DELAY2
        DSCL_OUTPUT
    }

    // Immediately after sending last bit, open up DDDR for control.
    DELAY1
    DSDA_INPUT
    DELAY1
    DSCL_IHIGH
    uint32_t timeout = 512;
    while (!READ_DSCL && timeout--) { /* wait for slave to release clock */ }
    DELAY1
    i = READ_DSDA;
    DELAY1
    DSCL_OUTPUT
    DELAY1
    return !!i;
}

#if I2CNEEDGETBYTE

I2CCODE unsigned char I2CFNCOLLAPSE(I2CPREFIX, GetByte)(uint8_t send_nak)
{
    unsigned char i;
    unsigned char ret = 0;

    DSDA_INPUT

    for (i = 0; i < 8; i++)
    {
        DELAY1
        DSCL_IHIGH
        uint32_t timeout = 512;
        while (!READ_DSCL && timeout--) { /* wait for slave to release clock */ }
        DELAY2
        ret <<= 1;
        if (READ_DSDA)
            ret |= 1;
        DSCL_OUTPUT
    }

    // Send ack.
    if (send_nak)
    {
    }
    else
    {
        DSDA_OUTPUT
    }

    DELAY1
    DSCL_IHIGH
    uint32_t timeout = 512;
    while (!READ_DSCL && timeout--) { /* wait for slave to release clock */ }
    DELAY1
    DSCL_OUTPUT
    DELAY1
    DSDA_IHIGH

    return ret;
}

#endif


// In case you want SCAN code

#if I2CNEEDSCAN

I2CCODE void I2CFNCOLLAPSE(I2CPREFIX, Scan)()
{
	int i;
	printf( "  " );
	for( i = 0; i < 16; i++ )
	{
		printf( " %x", i );
	}
	for( i = 0; i < 128; i++ )
	{
		if( ( i & 0xf ) == 0 )
		{
			printf( "\n%02x ", i );
		}
		SendStart();
		int b = SendByte( i<<1 );
		SendStop();
		printf( "%c ", b?'.':'#' );
	}
	printf( "\n" );
}
#endif

#define PIN_SCL_IOMUX IOMUX_PINCM39 //use absolutely arbitrary mappings that make zero sense
#define PIN_SDA_IOMUX IOMUX_PINCM40

static void i2c_enable(){
    IOMUX->SECCFG.PINCM[PIN_SCL_IOMUX] = IOMUX_PINCM_PC_CONNECTED | ((uint32_t) 0x00000001) | DL_GPIO_RESISTOR_PULL_UP | DL_GPIO_HIZ_ENABLE | IOMUX_PINCM_INENA_ENABLE | DL_GPIO_HYSTERESIS_DISABLE;
    IOMUX->SECCFG.PINCM[PIN_SDA_IOMUX] = IOMUX_PINCM_PC_CONNECTED | ((uint32_t) 0x00000001) | DL_GPIO_RESISTOR_PULL_UP | DL_GPIO_HIZ_ENABLE | IOMUX_PINCM_INENA_ENABLE | DL_GPIO_HYSTERESIS_DISABLE;
    i2c_ConfigI2C();
    GPIOA->DOESET31_0 = (1<<PIN_SDA) | (1<<PIN_SCL);
}

static void i2c_disable(){
    IOMUX->SECCFG.PINCM[PIN_SCL_IOMUX] = IOMUX_PINCM_PC_CONNECTED | ((uint32_t) 0x00000001) | DL_GPIO_RESISTOR_NONE | DL_GPIO_HIZ_ENABLE | IOMUX_PINCM_INENA_ENABLE | DL_GPIO_HYSTERESIS_DISABLE;
    IOMUX->SECCFG.PINCM[PIN_SDA_IOMUX] = IOMUX_PINCM_PC_CONNECTED | ((uint32_t) 0x00000001) | DL_GPIO_RESISTOR_NONE | DL_GPIO_HIZ_ENABLE | IOMUX_PINCM_INENA_ENABLE | DL_GPIO_HYSTERESIS_DISABLE;
    GPIOA->DOUTSET31_0 = (1<<PIN_SDA) | (1<<PIN_SCL); 
    GPIOA->DOECLR31_0 = (1<<PIN_SDA) | (1<<PIN_SCL); 
    //turn off GPIOs for low power
}

static int write_i2c(uint8_t addr, uint8_t *buf, size_t len, bool nostop){
    i2c_SendStart();
    if (i2c_SendByte((addr<<1) | 0x0)){
        i2c_SendStop(); //does this prevent peripherals from getting stuck in weird states?
        //nack returned from peripheral device
        return -1;
    }
    //address acknowledged, so continue
    for (int i = 0; i<len; i++){
        i2c_SendByte(buf[i]);
    }
    if (!nostop){
        i2c_SendStop();
    }
    return 0;
}

static int read_i2c(uint8_t addr, uint8_t *buf, size_t len){
    i2c_SendStart();
    if (i2c_SendByte((addr<<1) | 0x1)){
        i2c_SendStop(); //does this prevent peripherals from getting stuck in weird states?
        //nack returned from peripheral device
        return -1;
    }
    for (int i = 0; i<(len-1); i++){
        buf[i] = i2c_GetByte(false);
    }
    buf[len-1] = i2c_GetByte(true);
    i2c_SendStop();
    return 0;
}

//turn on everything associated with I2C
static void enable_i2c_subsystem(){
    DL_GPIO_setPins(GPIOA, GPIO_SENS_VDD_PIN);
    DL_GPIO_clearPins(GPIOA, GPIO_TX_PWR_EN_PIN);

    i2c_enable();
}

static void disable_i2c_subsystem(){
    DL_GPIO_clearPins(GPIOA, GPIO_SENS_VDD_PIN);
    DL_GPIO_setPins(GPIOA, GPIO_TX_PWR_EN_PIN);

    i2c_disable();
}

#endif //header guard