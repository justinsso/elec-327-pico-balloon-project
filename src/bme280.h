
#ifndef __BME280__
#define __BME280__

#include "config.h"
#include <stdint.h>
#include "ti_msp_dl_config.h"
#include "bme280.h"
#include <stdint.h>
#include <stddef.h>
#include <ti/driverlib/driverlib.h>
#include "i2cutil.h"


int bme280Init();
int bme280ReadValues(int *T, int *P, int *H);

#endif // __BME280__