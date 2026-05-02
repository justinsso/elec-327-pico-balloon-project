# master - integrated pico balloon firmware (SCAFFOLD)

> **Status: UNTESTED SCAFFOLD. Do not flash to a flight payload.**
> This folder exists so we have one place to assemble the integrated
> firmware as each subsystem stabilises. As of the latest commit, only
> the build itself has been verified - nothing has been run on hardware.

## Current status (2026-05-02)

**What works:**
  - The CCS project imports and builds cleanly (`master.out` is produced
    with no errors; the SDK 2.09 vs 2.10 mismatch is cosmetic).
  - The merged `master.syscfg` has no pin conflicts in the SysConfig GUI.
  - The GPS source files (`gps_uart.c`, `gps_parse.c`, `minmea*`) are the
    same files that were verified working in the
    `ATGM336H UART/uart_echo_interrupts_standby/` prototype - so the GPS
    code itself is known-good in isolation, just not re-verified inside
    `master/`.

**What is NOT done / NOT tested:**
  - **ADC is intentionally NOT implemented.** The teammate ADC branch
    (`adc12_single_conversion_vref_internal/`) is still in flux on the
    C-code side; only the SysConfig is reportedly stable.  Pulling it in
    now would mean chasing a moving target.  See "Adding the ADC" below
    for the merge plan once that branch settles.
  - **No hardware integration test has been run.** The build succeeds
    but `master.out` has not been flashed to any board, with or without
    GPS / Si5351 attached.  The first time someone flashes this, expect
    bring-up issues that did not appear in the standalone prototypes.
  - **`HAS_SI5351` is set to 0 in `main.c`.** This deliberately skips
    `radio_init()` because without the Si5351 breakout wired to PA17/PA18
    the I2C bus has no pullups, so any I2C transaction would hang the
    firmware in the `si5351lib.c` busy-wait.  Set to 1 only when the
    Si5351 board is physically present (or the bus has external pullups).
  - **The flight loop is a stub.** `flight_loop_on_rmc()` and
    `flight_loop_on_gga()` currently just blink an LED and print the fix
    over the debug UART.  None of the actual flight logic - "when do we
    transmit, what payload, how do we encode position into a WSPR
    message" - has been written.
  - **STANDBY low-power mode is configured but not exercised.** The main
    loop busy-spins between GPS lines for diagnostic prints; the chip
    will not actually deep-sleep until that spin is replaced with
    `__WFI()`.  Don't trust any battery-life estimates that assume
    STANDBY is working until that change is in.
  - **The pin map was copied verbatim from the prototype `.syscfg` files,
    not picked from the PCB schematic.**  If `hardware/`'s schematic
    routes a peripheral to different pins than the prototypes used, the
    firmware will silently disagree with the board.  This must be cross-
    checked before the PCB is populated and flashed.
  - **Bench testing has so far only been on the LaunchPad with breakout
    boards** (ATGM336H UART module, Si5351 breakout).  None of this code
    has run on the project's actual PCB.

## Roadmap to "this is real firmware"

In rough order of dependency:

  1. **Cross-check the pin map** in `master.syscfg` against the latest
     schematic in `hardware/`.  Update either the syscfg or the schematic
     so they agree.
  2. **Bench test the GPS path on a LaunchPad.**  With `HAS_SI5351 = 0`,
     wire up the ATGM336H to PA8/PA9, flash `master.out`, watch
     `[fix]`/`[alt]` lines come out of the debug UART once GPS gets a
     lock.
  3. **Bench test the radio path on a LaunchPad.**  Wire up the Si5351
     breakout to PA17/PA18 with proper I2C pullups (4.7k typical), set
     `HAS_SI5351 = 1`, flash, verify a continuous tone on the configured
     frequency with a receiver.
  4. **Merge in the ADC branch** once teammate's C code stabilises (see
     "Adding the ADC" below).
  5. **Write the actual flight loop logic** in `flight_loop_on_rmc()` -
     transmit cadence, payload encoding, battery-aware gating.
  6. **Replace the idle busy-spin with `__WFI()`** so STANDBY actually
     reduces current draw.  Verify on a LaunchPad with current
     measurement before trusting any flight-time estimate.
  7. **Hardware-in-loop test on the PCB** once the board is populated.
     This is the first time `master.out` runs on the real hardware - do
     not skip steps 1-6 trying to get there faster.
  8. **Long-running soak test** before any actual flight - leave the
     firmware running on a powered PCB for at least one full battery
     cycle and confirm it neither hangs nor leaks state.

## Pin map

| Pin   | Peripheral | Purpose                                  |
|-------|------------|------------------------------------------|
| PA0   | GPIO out   | `USER_LED_1` - heartbeat / GPS-fix blink |
| PA8   | UART1 TX   | GPS UART (to ATGM336H RX)                |
| PA9   | UART1 RX   | GPS UART (from ATGM336H TX)              |
| PA10  | UART0 TX   | Debug printf (XDS-110 backchannel)       |
| PA11  | UART0 RX   | Debug RX (LFCLK-clocked, wakes STANDBY)  |
| PA15  | GPIO out   | `USER_TEST` - general-purpose test pin   |
| PA17  | I2C1 SCL   | Si5351 clock                             |
| PA18  | I2C1 SDA   | Si5351 data                              |
| PA19  | DEBUGSS    | SWDIO                                    |
| PA20  | DEBUGSS    | SWCLK                                    |
| ???   | ADC        | TBD - waiting on teammate's ADC branch   |

These pin assignments came from the two prototype `.syscfg` files
verbatim.  They have NOT been cross-checked against the PCB schematic.

Free pins for future allocation (e.g. ADC, more LEDs): PA1-PA7, PA12-PA14,
PA16, PA21-PA31, all of port B.  Note that the ADC branch already wants
PA15 (channel 0), PA16 (channel 1), PA23 (VREF+), and PA0
(`CAP_MON_EN`) - so PA15 and PA0 will collide with what's currently in
master and need to be re-discussed.

## File layout

  - `master.syscfg`     - merged SysConfig: GPIO + both UARTs + I2C +
                          STANDBY0 + NONMAIN + EXHFMUX_XTAL clock tree.
  - `main.c`            - skeleton flight loop with `HAS_SI5351` and
                          `RADIO_CONTINUOUS_TX` build switches.  The
                          `flight_loop_*` hooks are where real flight
                          logic goes.
  - `gps_uart.[ch]`     - byte-level GPS UART buffer (RX ISR -> line
                          buffer)
  - `gps_parse.[ch]`    - thin wrapper over minmea that builds a fix
                          struct
  - `minmea.[ch]`       - third-party NMEA-0183 parser (see
                          `MINMEA_LICENSE.txt`)
  - `minmea_shim.c`     - `timegm` shim required by minmea on the TI
                          toolchain
  - `si5351lib.[ch]`    - Si5351 driver + radio helpers (only called
                          when `HAS_SI5351 = 1` in `main.c`)

## Reference projects (intentionally untouched)

These are the original single-subsystem projects.  They remain in the
repo so that if integration breaks, we can fall back to them and confirm
the hardware/wiring works in isolation:

  - `../ATGM336H UART/uart_echo_interrupts_standby/` - GPS-only
  - `../si5351_I2C_CCS/`                             - Si5351-only
  - `../adc12_single_conversion_vref_internal/`      - ADC-only (active)

Do NOT delete these once `master/` works.  They are the bring-up
fallbacks for future hardware revisions and for new teammates.

## Build switches (in `main.c`)

| `#define`             | Default | Set to 1 when...                       |
|-----------------------|---------|----------------------------------------|
| `HAS_SI5351`          | 0       | Si5351 is wired up with I2C pullups    |
| `RADIO_CONTINUOUS_TX` | 1       | Want continuous output after init      |

`RADIO_BASE_FREQ_HZ` defaults to 14078000 (20 m WSPR sub-band) and is
ignored when `HAS_SI5351 = 0`.

## How to import this project into CCS

The first time you open this folder in CCS:

  1. **File -> Import -> CCS Projects.**
  2. Browse to the repo root, select the `master` folder.
  3. Make sure "Copy projects into workspace" is **unchecked** so the
     project stays linked to the repo.
  4. Click Finish.
  5. Right-click the project -> **Properties -> General** -> verify
     device is `MSPM0G3507`, package `LQFP-64(PM)`, SDK is whatever
     2.x version you have installed (currently 2.09 on the verified
     machine; the syscfg cliArgs comment says 2.10 but it's tolerant).
  6. Open `master.syscfg` in the SysConfig GUI and save it once - this
     regenerates `Debug/ti_msp_dl_config.[ch]` and confirms no pin
     conflicts.
  7. Build.  First build takes a minute because SysConfig runs from
     scratch.

## Adding the ADC (when teammate's branch is stable)

Two pin conflicts will need to be resolved with the teammate before
merging:

  - **PA15** in master is `USER_TEST` (a free GPIO).  The ADC project
    wants PA15 for channel 0.  Easy: drop `USER_TEST`, give PA15 to ADC.
  - **PA0** in master is `USER_LED_1` (heartbeat blink).  The ADC project
    wants PA0 for `CAP_MON_EN` (cap-monitor enable, open-drain).  Both
    are functional - need to pick which one keeps PA0 and which one
    moves.  Probably driven by what the schematic says.

Once decisions are made, the merge in `master.syscfg` is:
  1. Open `master.syscfg` in the SysConfig GUI.
  2. Add an ADC12 instance, set `repeatMode = true`, configure channels
     and sample times to match the teammate's ADC syscfg.
  3. Add a VREF instance with `vrefPosPin = PA23` (or wherever).
  4. Add the `CAP_MON_EN` GPIO (port A, pin per pinout decision,
     open-drain, init SET) to the existing `GPIO_LEDS` instance.
  5. Add ADC source files to this folder.  Hook reads into
     `flight_loop_on_rmc()` so battery / temperature can gate transmits.

## Power policy

The merged project keeps `STANDBY0` from the GPS prototype.  That means
the MCU is *expected* to deep-sleep between events, but currently does
not because `main()` busy-spins.  Two implications:

  - Replace the idle spin with `__WFI()` once you no longer need the
    diagnostic byte counter.
  - On wake, the I2C peripheral registers may need to be re-initialised
    before talking to the Si5351 again.

## Sanity checklist before flight

This is a placeholder to populate as integration progresses.  None of
these have been ticked yet:

  - [ ] Pin map matches the PCB schematic.
  - [ ] GPS path verified on bench (`[fix]` lines appear with antenna).
  - [ ] Si5351 path verified on bench (continuous tone on receiver).
  - [ ] ADC integrated and battery / temperature reads sensible.
  - [ ] Flight loop logic written.
  - [ ] `__WFI()` in idle path; current draw measured in standby.
  - [ ] Soak test passed on the populated PCB.
  - [ ] Range / RF check at low power before going to full output.
