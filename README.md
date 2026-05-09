# ELEC 327 Picoballoon Tracker

A lightweight, solar-powered HF picoballoon tracker built from scratch for ELEC 327
(Digital Systems Laboratory) at Rice University, Spring 2026. The board sleeps on
supercap power, wakes on an RTC interval, acquires a GPS fix, samples its
environment, and transmits position and telemetry over **WSPR** and **JS8Call** on
the 20m amateur radio band — where a global network of receivers logs the signal
and reports it back to public databases like [WSPRnet](https://www.wsprnet.org).

> **Project website:** _coming soon_ — will be hosted at
> `https://justinsso.github.io/elec-327-pico-balloon-project/`
> once the `docs/` directory is published via GitHub Pages.

## Team

- [@justinsso](https://github.com/justinsso)
- [@b0nkit](https://github.com/b0nkit)
- [@yspacedev](https://github.com/yspacedev)

Course: **ELEC 327 — Digital Systems Laboratory**, Rice University, Spring 2026
(Instructor: Caleb Kemere). [Final project assignment](https://elec327.github.io/final_project/).

---

## What it does

A picoballoon is a small, latex- or mylar-based balloon that floats at altitude
for days to weeks on negligible payload. To be useful as an atmospheric tracker,
the payload has to be:

- **Small enough** that the balloon can lift it (target: a few grams).
- **Self-powered**, because there is no way to swap a battery in flight.
- **Loud enough on the radio** that a tiny antenna and milliwatt-class transmitter
  can be picked up by ground stations across the planet.

This board addresses all three. The MSPM0G3507 sleeps in `STANDBY` between
transmit windows, draws power from a single 5 F supercapacitor charged by a
small polycrystalline solar panel through a boost converter, and uses the
Si5351A clock generator to synthesize precise RF tones for narrow-band digital
modes (WSPR and JS8) that are decodable far below the noise floor.

## System Overview

| Subsystem        | Component                       | Status            | Notes                                                                                  |
| ---------------- | ------------------------------- | ----------------- | -------------------------------------------------------------------------------------- |
| Microcontroller  | TI MSPM0G3507                   | Working           | Drives all peripherals; sleeps in `STANDBY1` between transmit windows.                 |
| GPS              | ATGM336H                        | Working           | NMEA 0183 over UART at 9600 8N1; PPS wired but currently unused.                       |
| RF Synthesizer   | Si5351A                         | Working           | I²C-controlled three-output PLL. Driver supports quadrature outputs and WSPR/JS8 tone changes via PLL-only updates (multisynth divider held constant for fast, glitch-free frequency shifts). |
| Reference Clock  | 25 MHz TCXO (0.5 ppm)           | On board          | Provides Si5351 reference; required for the frequency stability WSPR/JS8 demand.       |
| Energy Storage   | Abracon 5 F, 5.5 V supercap     | On board          | ~48 J usable between 5.5 V and 3.3 V cutoff.                                           |
| Power Source     | Polycrystalline solar panel     | On board          | Connected through a boost converter for tracking and rail flexibility.                 |
| Sensors          | BME280, LTR390                  | On board          | Temperature, pressure, humidity (BME280); ambient light + UVA (LTR390).                |
| RF Amplifier     | _Buffer-gate amplifier (160 mW)_ | **Out of scope**  | Designed but **not populated** on this revision. See [Future Work](#future-work).      |
| RF Filters       | _4th-order inverse Chebyshev LC_ | **Out of scope**  | Harmonic-suppression filter designed but **not populated** on this revision.           |

**Status legend**

- **Working** — implemented in firmware, bench-verified.
- **On board** — soldered or in BOM, not yet exercised end-to-end in firmware.
- **Out of scope** — intentionally excluded from this revision; documented for future iteration.

## Radio Protocols

- **WSPR** (Weak Signal Propagation Reporter) — 2-minute frames carrying
  callsign + 4-character grid + power. Decodable at extremely low SNR; reception
  reports are aggregated worldwide on [WSPRnet](https://www.wsprnet.org). We use
  the [WSPR-style telemetry encoding](https://qrp-labs.com/flights/s4#protocol)
  to pack altitude, temperature, and battery voltage into the otherwise-free
  callsign/grid fields.
- **JS8Call** — keyboard-to-keyboard messaging built on top of FT8's tone
  alphabet. Carries richer telemetry packets than WSPR can fit.

Transmit band: **20 m (~14 MHz)**.

## Power Architecture

The board is designed for perpetual solar-powered flight with no battery
replacement and no human intervention after launch:

1. Solar panel charges the supercapacitor through a boost converter.
2. The MCU sits in `STANDBY1` between transmit windows; an RTC alarm wakes it.
3. On wake, the MCU powers up the GPS module and waits for a fix (signaled by
   PPS pulses appearing on a GPIO).
4. Once the fix is acquired, the MCU reads position/velocity/time, syncs its
   RTC to GPS time, and powers the GPS module back down.
5. The MCU enables the I²C sensors, reads temperature/pressure/humidity/light,
   and disables them.
6. The MCU configures the Si5351 for the chosen mode, gates power to the RF
   chain, and clocks out the encoded WSPR (or JS8) tone sequence aligned to
   the protocol's start-of-frame timing.
7. After transmission, everything except the MCU is gated off and the MCU
   returns to `STANDBY1`.

A future revision will gate transmit cadence on supercap voltage so that the
board self-throttles at night or during low-insolation conditions.

## Telemetry Carried

Per transmission:

- GPS latitude, longitude, altitude
- Barometric pressure, humidity, temperature
- Solar panel voltage, supercap voltage
- Charge/discharge state
- MCU uptime
- _(planned)_ Visible-light intensity, UVA index

## MSPM0 Hardware Modules Used

The ELEC 327 final-project rubric awards credit for using MSPM0 hardware
peripherals beyond those covered in lab. This project exercises:

| Module        | Role                                                                                       |
| ------------- | ------------------------------------------------------------------------------------------ |
| **UART** (×2) | UART0 = XDS-110 backchannel for `printf` debug; UART1 = NMEA stream from the ATGM336H GPS. |
| **I²C**       | 400 kHz bus to the Si5351A clock generator and the BME280/LTR390 sensors.                  |
| **GPIO**      | Power gating to GPS / RF chain / sensors; PPS input from GPS; status LEDs.                 |
| **RTC**       | Wakes the MCU from `STANDBY1` on a programmed interval (planned: 2-minute WSPR cadence).   |
| **SYSCTL**    | Manages low-power mode entry/exit and clock-tree configuration.                            |
| **ADC**       | _(planned)_ Reads supercap voltage and solar-panel voltage for power-policy decisions.     |

All of UART, I²C, RTC, and ADC are outside the scope of the lab modules
(TIMG/TIMA timer interrupts, PWM, SPI transmit), so the rubric's "new module"
requirement is met several times over.

## Repository Structure

```
.
├── README.md
├── docs/                           # Project website (GitHub Pages source)
├── hardware/                       # KiCad project, fab files, footprints
│   ├── picoballoon-transmitter.kicad_sch
│   ├── picoballoon-transmitter.kicad_pcb
│   ├── fab/                        # Gerbers, drills, paste, job file
│   ├── amplifier-version/          # Variant with RF amp populated (out of scope this revision)
│   ├── hardware-old/               # Previous board revision, kept for reference
│   └── Simulations/                # LTspice simulations (filter, amp)
├── ATGM336H UART/                  # GPS firmware subproject (CCS)
│   ├── uart_echo_interrupts_standby/
│   │   ├── gps_uart.[ch]           # ISR-driven NMEA line buffer
│   │   ├── gps_parse.[ch]          # NMEA dispatch
│   │   ├── minmea.[ch]             # Vendored NMEA parser (MIT)
│   │   └── minmea_shim.c           # ticlang compatibility for timegm()
│   ├── uart_pin_plan.md            # UART assignments and pin map
│   ├── syscfg_changes.md           # SysConfig steps to add UART1
│   └── pc_test/                    # Host-side parser smoke test (Linux/macOS)
└── si5351_I2C_CCS/                 # Si5351 driver subproject (CCS)
    ├── si5351lib.h                 # Public driver API
    ├── si5351lib.c                 # Driver impl: I²C transfers, PLL/multisynth math,
    │                               # Farey-sequence rational approximation, quadrature
    │                               # output, WSPR/JS8 frequency-change helpers
    ├── si5351.syscfg               # I²C1 on PA17/PA18, 400 kHz
    └── si5351_workspace.theia-workspace
```

## Build & Flash

Both firmware subprojects use **TI Code Composer Studio** (Theia-based; tested
with CCS 20.x and the **MSPM0 SDK 2.10.00.04** with the **ti-cgt-armllvm**
("ticlang") toolchain) and are imported as standard CCS projects.

### Hardware target

- TI **LP-MSPM0G3507** LaunchPad for bring-up, then the custom board for flight.
- Programmer/debugger: the on-board **XDS-110** (USB-C on the LaunchPad).

### One-time setup

1. Install Code Composer Studio.
2. Inside CCS: **Help → Install MSPM0 SDK** and select 2.10.00.04 (or newer 2.x).
3. Clone this repo and import the desired subproject:
   **File → Import → CCS Projects** → select `ATGM336H UART/uart_echo_interrupts_standby`
   or `si5351_I2C_CCS`.

### GPS subproject (`ATGM336H UART/uart_echo_interrupts_standby`)

This project requires a one-time SysConfig step to add the second UART
instance — see
[`ATGM336H UART/syscfg_changes.md`](ATGM336H%20UART/syscfg_changes.md) for the
exact click-by-click. After that:

```
Build → clean
Build → build
Run  → debug   (flashes via XDS-110 and breaks at main())
```

Open a serial terminal at **9600 8N1** on the XDS-110 virtual COM port. With
the GPS wired to PA8 (MCU TX → GPS RX) / PA9 (MCU RX ← GPS TX), expect:

```
[boot] MSPM0 GPS bring-up online.
[rmc] valid=1  lat=29.71640  lon=-95.40180  spd=0.4kn  03:14:22  30/04/2026
```

A standalone host-side parser test for `gps_parse.c` lives in
`ATGM336H UART/pc_test/` — `make` and `./test_gps_pc` on Linux/macOS.

### Si5351 subproject (`si5351_I2C_CCS`)

Already configured with **I²C1 on PA17 (SCL) / PA18 (SDA)** at 400 kHz. Build
and flash the same way; the Si5351 must be wired on the same I²C bus with a
3.3 V supply and external pull-ups (~4.7 kΩ at 400 kHz fast-mode).

## BOM & Cost

Target BOM cost: **~$20** (currently ~$14 from Mouser + ~$4 for the PCB +
sensor cost).

- [Mouser cart](https://www.mouser.com/Tools/Project/Details?projectGUID=c7d26487-c172-4645-9b8e-ddc7e1da9bd4)
- [Amazon cart](https://www.amazon.com/cart/smart-wagon?newItems=13fe82f1-042d-4d15-b689-4eb8626364ee,1&ref_=sw_refresh)

## Results

> **Status:** assembly and bench testing in progress. This section will be
> populated as measurements come in. Placeholders below are the metrics we
> intend to report:

- **Sleep current draw** (target: < 10 µA in `STANDBY1`): _TBD_
- **GPS fix time from cold start**: _TBD_
- **Si5351 frequency accuracy on 20 m** (vs. SDR / counter): _TBD_
- **Transmit power into 50 Ω** (with current driver topology, no amplifier): _TBD_
- **Bench WSPR reception** (loop-back to local SDR): _TBD_
- **First over-the-air WSPR reception logged on WSPRnet**: _TBD_
- **Source lines of code** (`cloc` over `ATGM336H UART/` and `si5351_I2C_CCS/`,
  excluding vendored `minmea` and CCS-generated files): _TBD_

## Future Work

- **Populate the RF amplifier and harmonic-suppression filter** designed in
  `hardware/amplifier-version/`. The current revision transmits at the Si5351's
  native drive level into a simple matching network; adding the buffer-gate
  amplifier brings output to ~160 mW (the legal WSPR power class for this
  hardware) and the 4th-order inverse-Chebyshev LP filter suppresses harmonics
  to roughly −43 dBc on 20 m as required for unattended transmission.
- **Day/night power policy** driven by ADC measurements of supercap and panel
  voltage: full-power 2-frame transmissions in daylight, JS8-only at dusk,
  beacon-skip at night.
- **PPS-based time discipline** for sub-second WSPR start-of-frame alignment
  without keeping the GPS module powered.
- **Mechanical work**: balloon envelope selection, payload enclosure, antenna
  (a quarter-wave wire works at 20 m), and pre-flight float testing.

## References

- [Traquito Tracker](https://traquito.github.io/) — open-source picoballoon design family with a similar architecture.
- [WSPR Telemetry Protocol](https://qrp-labs.com/flights/s4#protocol) — how the WSPR callsign/grid fields are repurposed for telemetry.
- [Picoballoons by K9YO](https://sites.google.com/view/picoballoonsbyk9yo/transmitter) — battle-tested transmitter design notes.
- [FT8 library in C](https://github.com/kgoba/ft8_lib) — reference encoder for FT8/JS8 tone sequences.
- [JS8Call source](https://github.com/js8call/js8call/blob/main/JS8.cpp) — protocol reference.
- [minmea](https://github.com/kosma/minmea) — the MIT-licensed NMEA parser vendored in `ATGM336H UART/`.
- Magnusson (2024–2025) — Farey-sequence rational-approximation routine adapted in `si5351_I2C_CCS/si5351lib.c` for computing PLL fractional dividers (MIT licensed).
- [LC Filter Design Tool](https://markimicrowave.com/technical-resources/tools/lc-filter-design-tool/) — used for the harmonic-suppression filter design.
