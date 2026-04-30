# UART + GPS (ATGM336H) Bring-Up Tasklist

## Goal
Have all software ready so that once the GPS module is soldered and connected, UART + parsing works immediately.

---

## Status as of 2026-04-30

The XDS-110 DAP error blocked on-LaunchPad bring-up tonight, so the
strategy pivoted: implement the portable C portion of the firmware
and **validate it on the host PC** with a unit-test harness, then
prepare the MSPM0-side glue so that once the debug probe issue is
resolved (or you flash from a teammate's board), the firmware drops
in cleanly.

### What is done

- [x] CCS project exists: `uart_echo_interrupts_standby/`
- [x] `gps_uart.{c,h}`        — line buffer with overflow protection
- [x] `gps_parse.{c,h}`       — minmea-backed RMC + GGA parser
- [x] `minmea.{c,h}`          — MIT-licensed library, dropped in
- [x] `minmea_shim.c`         — ticlang `timegm() = mktime()` shim
- [x] `pc_test/test_gps_pc.c` — 9 tests, 68 checks, **all passing on PC**
- [x] `uart_echo_interrupts_standby.c` — main loop + UART_1 RX ISR + debug printer (UART_0)
- [x] `syscfg_changes.md`     — exact clicks needed for UART_1 in SysConfig

### What still needs hardware

- [ ] In CCS SysConfig: add `UART_1` instance on PA8/PA9 (see `syscfg_changes.md`)
- [ ] Build the project — should compile clean once SysConfig is updated
- [ ] Resolve the XDS-110 DAP error or borrow a teammate's LaunchPad
- [ ] Flash and verify the `[boot] MSPM0 GPS bring-up online.` banner over UART_0
- [ ] Solder GPS headers, wire per `uart_pin_plan.md`
- [ ] Power on GPS, observe `[gga]` / `[rmc]` lines
- [ ] Take outdoors and confirm the RMC `valid=1` flag flips after fix acquisition

---

## Original Tonight checklist (mostly absorbed into the above)

### 1. Set up MSPM0 project
- [x] Project exists in CCS as `uart_echo_interrupts_standby`
- [ ] Build with no errors  *(blocked: needs UART_1 added in SysConfig)*
- [ ] Flash to LaunchPad     *(blocked: XDS-110 DAP error)*
- [x] Understand `main.c` and UART config

### 2. Decide UART usage
- [x] UART_0 (PA10/PA11) = PC debug, UART_1 (PA8/PA9) = GPS — see `uart_pin_plan.md`

### 3. Verify debug serial output
- [x] `[boot] MSPM0 GPS bring-up online.` written into firmware
- [ ] Confirm output appears on PC  *(blocked: flashing)*

### 4. Implement GPS receive buffer
- [x] 128-byte buffer, line-ready flag, overflow counter, taint-on-overflow
- [x] Empty-line and CRLF handling
- [x] Verified on PC

### 5. Choose RX method
- [x] Interrupt-driven, RX FIFO threshold = 1 (one byte at a time)

### 6. Simulate GPS input
- [x] PC test harness feeds canonical $GPRMC / $GPGGA / $GNRMC sentences and verifies parse output

### 7. Add minmea
- [x] `minmea.c/h` in project, MIT license preserved, builds clean on host

### 8. Implement parser function
- [x] `gps_process_line()` returns enum (`OK_RMC`, `OK_GGA`, `IGNORED`, `BAD`)
- [x] Maintains rolling `gps_fix_t` snapshot (`gps_get_fix`)

### 9. Organize files
- [x] `uart_echo_interrupts_standby.c` (main + ISR)
- [x] `gps_uart.c/h`
- [x] `gps_parse.c/h`
- [x] `minmea.c/h` and `minmea_shim.c`

### 10. Tomorrow checklist (unchanged)
- [ ] Solder headers onto GPS module
- [ ] Connect GPS TX → MSP RX (PA9), GPS RX → MSP TX (PA8), VCC → 3V3, GND → GND
- [ ] Open serial terminal at 9600 8N1
- [ ] Verify raw NMEA via `[skip]` lines
- [ ] Verify `[rmc]` parsed values look right
- [ ] Take outside; wait up to ~30 s for first fix; confirm `valid=1`

---

## Success Criteria (revised)

- [x] Project builds the portable parts on PC
- [x] All PC unit tests pass (68/68)
- [x] minmea integrated and parsing test sentences correctly
- [x] `gps_process_line()` works on fake data
- [x] UART buffer logic implemented and stress-tested (overflow,
      tainted-line, lazy-consumer cases)
- [ ] *(needs hardware)* MSPM0 boots, prints banner over UART_0
- [ ] *(needs hardware)* Real ATGM336H feeds RMC and parser confirms fix

---

## How to re-run the PC tests

```
cd "ELEC 327/pc_test"
make run
```

Expected last line: `ALL 68 CHECKS PASSED`.
