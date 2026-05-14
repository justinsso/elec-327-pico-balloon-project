# UART Pin & Peripheral Plan — Picoballoon Project

Living reference. Keep in sync with `uart_gps_bringup_tasklist.md`.

## Hardware

- **MCU:** MSPM0G3507 on LP-MSPM0G3507 LaunchPad
- **GPS:** ATGM336H, NMEA 0183 ASCII out, default **9600 baud 8N1**, 3.0–5.0 V VCC, 3.3 V logic

## UART Assignment

| UART | Pins | Role | Baud | Clock | Notes |
|------|------|------|------|-------|-------|
| UART0 | PA10 (TX) / PA11 (RX) | **PC debug** via XDS-110 backchannel | 9600 (from `uart_echo_interrupts_standby` example) | LFCLK | Do NOT repurpose. Backed by jumpers J21 1:2, J22 1:2, J101 7-8 + 9-10. |
| UART1 (planned) | PA8 (TX) / PA9 (RX) | **GPS ATGM336H** | 9600 | MCLK (TBD in SysConfig) | To be added in tomorrow's session. |

### Why two UARTs

The XDS-110 debugger wires UART0 (PA10/PA11) straight to the USB virtual COM port — that's how `printf`-style debugging reaches the PC. If we put GPS on UART0 we lose debug visibility. Using UART1 for GPS keeps both channels alive simultaneously. 

### Wiring (tomorrow, after soldering GPS headers)

```
GPS module          MSPM0 LaunchPad
---------          ----------------
VCC       <------>  3V3 (any 3V3 header pin, e.g. J1_1)
GND       <------>  GND (any GND, e.g. J2_20)
TXD       <------>  PA9  (MCU RX)   ; GPS talks -> MCU listens
RXD       <------>  PA8  (MCU TX)   ; MCU talks -> GPS listens (only needed for config)
PPS       <------>  unused for now  (optional: route to a GPIO for timing later)
```

Important: GPS-TX crosses to MCU-RX and vice versa. Signal levels are 3.3 V on both sides — no level shifter needed.

## Example Project Used as Baseline

`uart_echo_interrupts_standby` — imported from
`C:\ti\mspm0_sdk_2_09_00_01\examples\nortos\LP_MSPM0G3507\driverlib\uart_echo_interrupts_standby\`

CCS project name after import:
`uart_echo_interrupts_standby_LP_MSPM0G3507_nortos_ticlang`

Key symbols to remember:

- `UART_0_INST` — the UART0 instance handle (defined in auto-generated `ti_msp_dl_config.h`)
- `UART_0_INST_IRQHandler` — the RX ISR (in `uart_echo_interrupts_standby.c`)
- `DL_UART_Main_receiveData(UART_0_INST)` — read one RX byte
- `DL_UART_Main_transmitData(UART_0_INST, b)` — send one TX byte
- `GPIO_LEDS_USER_LED_1_PIN` — LED1 on PA0 (toggled on each RX byte)

## Pin-Conflict Watchlist

Avoid using any of these pins for other things later:

- PA0, PA15 — LEDs in the example (PA15 just for test)
- PA10, PA11 — UART0 backchannel (permanent)
- PA19, PA20 — SWD debug (permanent)
- PA8, PA9 — reserved for UART1 (GPS, coming tomorrow)

## Next Session (tomorrow)

1. Add second UART instance in SysConfig → `UART_1` on PA8/PA9, MCLK source, 9600, RX interrupt on, FIFO enabled (RX threshold 1).
2. Implement 128-byte line buffer + `\n` terminator logic in `UART_1_INST_IRQHandler`.
3. Keep UART0 TX as the path for `printf`-style debug messages.
4. Feed a hard-coded `$GNRMC,...` sentence into the buffer to test before plugging in the real GPS.
5. Drop in `minmea.c` / `minmea.h` and call `minmea_parse_rmc()`.
