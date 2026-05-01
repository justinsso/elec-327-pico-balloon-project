# Si5351 Code Summary 

## New/Updated Functions and Other changes
- Using polling since the transmission runs very quickly anyway and the CPU processing an interrupt might end up causing more overhead than polling for such a short time

### Sysconfig:
- disabled Controller Interrupts so that the hardware doesn't crash when using  standalone polling logic (Gemini recommendation)

### si5351lib.c
- created header file
- removed pico sdk functions (like i2c_write_blocking)
- updated si5351_read_reg, write_reg
- for set_pll and set_div, wrote logic for 9-byte FIFO (Since Gemini says MSPM0 has 8-bit hardware FIFO limit)
- created functions: radio_init, start_output, change_freq, stop 


main.c has, in order, 
1. Luke's original code (commented out), 
2. write/read code (commented out and explained below)
3. current test

So far, the value 0x80 (128 in base-10) has been written to register 16 on the si5351 and read  back from register 16 successfully 
by tracking the variable that had the read value in the Debugger menu.
This was all suggested by Gemini but was checked with the datasheet. According to the datasheet, Register 16 is Clock 0 output and 
writing 0x80 powers it down. 

The next test is to try to emit a standard 20m JS8/WSPR frequency - 14.078 MHz. That's what the current code in main is for. 

## Questions
- what are the a,b,c parameters of set_pll? how does that function work/what are the proposed changes doing?
- updates for si5351_init? Ankit's gemini chat "Si5351 Clock Generator for MSPM0" had ideas on changes
- what's radio_init supposed to be? Also gemini generated.

## BSL 
1. BSL shouldn’t matter
2. Code won’t run after power cycling if we stay in debug mode, either flash at first or leave the debug mode before power cycling

## References

1. Datasheet: https://cdn-shop.adafruit.com/datasheets/Si5351.pdf
2. AN619: https://www.skyworksinc.com/-/media/Skyworks/SL/documents/public/application-notes/AN619.pdf

Everything below is from the example code's readme, left for now since it might be a good reference.

## Peripherals & Pin Assignments 

| Peripheral | Pin | Function |
| --- | --- | --- |
| GPIOA | PA0 | Open-Drain Output |
| GPIOA | PA15 | Standard Output |
| SYSCTL |  |  |
| I2C1 | PB3 | I2C Serial Data line (SDA) |
| I2C1 | PB2 | I2C Serial Clock line (SCL) |
| EVENT |  |  |
| DEBUGSS | PA20 | Debug Clock |
| DEBUGSS | PA19 | Debug Data In Out |

## BoosterPacks, Board Resources & Jumper Settings

Visit [LP_MSPM0G3507](https://www.ti.com/tool/LP-MSPM0G3507) for LaunchPad information, including user guide and hardware files.

| Pin | Peripheral | Function | LaunchPad Pin | LaunchPad Settings |
| --- | --- | --- | --- | --- |
| PA0 | GPIOA | PA0 | J27_9 | <ul><li>PA0 is 5V tolerant open-drain so it requires pull-up<br><ul><li>`J19 1:2` Use 3.3V pull-up<br><li>`J19 2:3` Use 5V pull-up</ul><br><li>PA0 can be connected to LED1<br><ul><li>`J4 ON` Connect to LED1<br><li>`J4 OFF` Disconnect from LED1</ul></ul> |
| PA15 | GPIOA | PA15 | J3_30 | <ul><li>This pin can be used for testing purposes in boosterpack connector<ul><li>Pin can be reconfigured for general purpose as necessary</ul></ul> |
| PB3 | I2C1 | SDA | J1_10 | <ul><li>PB3 can be connected to an on-board pull-up resistor<br><ul><li>`R60` is not soldered by default<br><li>Solder `R60` to use on-board pull-up</ul></ul> |
| PB2 | I2C1 | SCL | J1_9 | <ul><li>PB2 can be connected to an on-board pull-up resistor<br><ul><li>`R59` is not soldered by default<br><li>Solder `R59` to use on-board pull-up</ul></ul> |
| PA20 | DEBUGSS | SWCLK | N/A | <ul><li>PA20 is used by SWD during debugging<br><ul><li>`J101 15:16 ON` Connect to XDS-110 SWCLK while debugging<br><li>`J101 15:16 OFF` Disconnect from XDS-110 SWCLK if using pin in application</ul></ul> |
| PA19 | DEBUGSS | SWDIO | N/A | <ul><li>PA19 is used by SWD during debugging<br><ul><li>`J101 13:14 ON` Connect to XDS-110 SWDIO while debugging<br><li>`J101 13:14 OFF` Disconnect from XDS-110 SWDIO if using pin in application</ul></ul> |

### Device Migration Recommendations
This project was developed for a superset device included in the LP_MSPM0G3507 LaunchPad. Please
visit the [CCS User's Guide](https://software-dl.ti.com/msp430/esd/MSPM0-SDK/latest/docs/english/tools/ccs_ide_guide/doc_guide/doc_guide-srcs/ccs_ide_guide.html#sysconfig-project-migration)
for information about migrating to other MSPM0 devices.

### Low-Power Recommendations
TI recommends to terminate unused pins by setting the corresponding functions to
GPIO and configure the pins to output low or input with internal
pullup/pulldown resistor.

SysConfig allows developers to easily configure unused pins by selecting **Board**→**Configure Unused Pins**.

For more information about jumper configuration to achieve low-power using the
MSPM0 LaunchPad, please visit the [LP-MSPM0G3507 User's Guide](https://www.ti.com/lit/slau873).

## Example Usage

Connect SDA and SCL between I2C Controller and Target.
Note that I2C requires pull-up resistors. Internal pull-ups can be enabled in
SysConfig (see datasheet for resistance specification), but external pull-ups
might be required based on I2C speed and capacitance. External pull-ups can be
connected or enabled using the LaunchPad.
Compile, load and run the example.
LED2 will toggle periodically if transmission and reception were successful.
LED2 will remain off if there is a problem during initialization.
LED2 will remain on if there is a problem during data transfers.
USER_TEST_PIN GPIO will mimic the behavior of the LED pin on the BoosterPack header and can be used to verify the LED behavior.
