# ELEC 327 Picoballoon Tracker

A lightweight, solar-powered HF picoballoon tracker built from scratch for ELEC 327
(Digital Systems Laboratory) at Rice University, Spring 2026. The board is designed
to sleep on supercap power, wake on an RTC interval, acquire a GPS fix, sample its
environment, and transmit position and telemetry over **WSPR** and **JS8Call** on
the 20 m amateur band — where a global network of receivers logs the signal and
reports it to public databases like [WSPRnet](https://www.wsprnet.org).

> **Project website:** —
> `https://justinsso.github.io/elec-327-pico-balloon-project/`

## Team

| Name              | GitHub |
| ----------------- | ------ |
| Ankit Burudgunte  | [@b0nkit](https://github.com/b0nkit) |
| Luke Ritter       | [@yspacedev](https://github.com/yspacedev) |
| Justin So         | [@justinsso](https://github.com/justinsso) |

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

The board addresses all three. The MSPM0G3507 is the brain; supercaps charged
by a small solar panel power everything; an Si5351A clock generator synthesizes
precise RF tones for narrow-band digital modes (WSPR and JS8) that decode well
below the noise floor. The 20 m amateur band gives long propagation paths
during daytime hours.

## System Overview

| Subsystem        | Component                          | Status            | Notes                                                                                  |
| ---------------- | ---------------------------------- | ----------------- | -------------------------------------------------------------------------------------- |
| Microcontroller  | TI MSPM0G3507                      | Bring-up          | Custom PCB; flashed and reachable via SWD. Sleep/wake state machine is design-only.    |
| GPS              | ATGM336H                           | Working           | NMEA 0183 over UART at 9600 8N1, parsed with `minmea`. PPS wired but unused.           |
| RF Synthesizer   | Si5351A                            | Working           | I²C driver with PLL math, Farey rational approximation, quadrature outputs, and PLL-only frequency-shift helpers for WSPR/JS8. |
| Reference clock  | 25 MHz TCXO (0.5 ppm)              | On board          | Si5351 reference. WSPR's ~1.5 Hz tone spacing at 14 MHz needs this stability.          |
| Energy storage   | 2× Knowles 7 F, 2.7 V supercap     | On board          | In series → 3.5 F effective at 5.4 V. ~51 J at full charge; useable energy depends on rail-collapse cutoff. |
| Power source     | Polycrystalline solar panel        | On board          | Geometry and mounting still being characterized.                                       |
| Sensors          | BME280, LTR390                     | On board          | On the I²C bus. Firmware drivers not implemented in this revision.                     |
| RF amplifier     | Buffer-gate amplifier (DMG2302 driver) | **Out of scope**  | Designed and simulated, **not populated**. See [Future Work](#future-work).            |
| RF filters       | 5th-order Elliptic LPF             | **Out of scope**  | Designs for both 20 m (15 MHz cutoff) and 10 m (30 MHz cutoff) exist; **not populated**. |
| RF switch        | SKY13350-385LF (×2)                | **Out of scope**  | Only needed if the amplifier and band-switching are populated.                         |

**Status legend**

- **Working** — implemented in firmware, exercised on hardware.
- **Bring-up** — hardware is alive, foundational debug works, but full integration is pending.
- **On board** — soldered or in BOM, no firmware driver yet.
- **Out of scope** — intentionally excluded from this revision. See Future Work.

## Original proposal vs final scope

The team's original goals for this revision included a populated RF amplifier and
harmonic-suppression filter, an end-to-end firmware state machine driving WSPR/JS8
transmissions, and a ~$20 BOM target. Reality after schematic capture and bench
work:

- **RF amp + filters out of scope.** Designs (DMG2302 buffer-gate amp + 5th-order
  Elliptic LPFs for 20 m and 10 m) and Marki Microwave simulations are committed to
  the repo, but neither was populated on this revision to keep the bring-up surface
  small. The Si5351 drives the antenna match directly.
- **Single band shipped.** Both 20 m and 10 m were considered; only the 20 m path
  is exercised in firmware and matched at the antenna.
- **BOM expanded.** The original ~$20 target moved to a roughly **mid-tens-of-dollars**
  estimate after RF parts, two supercaps in series for headroom, and tariffs were
  factored in. Several components — including the **MSPM0G3507** and pieces Luke
  brought in from prior work — did not need to be re-ordered, so the team's
  out-of-pocket cost is lower than a from-scratch build.
- **Firmware integration is design-only.** GPS NMEA parsing and Si5351 frequency
  synthesis are working drivers; the wake/transmit state machine, WSPR encoder, and
  sensor reads are designed but not yet integrated.

## Radio Protocols

- **WSPR** (Weak Signal Propagation Reporter) — 2-minute frames carrying
  callsign + 4-character grid + power. Decodable at extremely low SNR; reception
  reports are aggregated worldwide on [WSPRnet](https://www.wsprnet.org). Uses
  the [WSPR-style telemetry encoding](https://qrp-labs.com/flights/s4#protocol)
  to pack altitude, temperature, and battery voltage into the otherwise-free
  callsign/grid fields.
- **JS8Call** — keyboard-to-keyboard messaging built on top of FT8's tone
  alphabet. Carries richer telemetry packets than WSPR can fit.

Transmit band: **20 m (~14 MHz)**.

## Power Architecture (intended flow)

The board is *designed* for perpetual solar-powered flight with no battery
replacement. The flow below is the intended state machine; integration in
firmware is future work for this revision.

1. Solar panel charges the supercap pair through overvoltage-limited charging.
2. The MCU sits in `STANDBY1` between transmit windows; an RTC alarm wakes it.
3. **Check power** — ADC reads the supercap and panel voltage dividers; if
   energy is below threshold, skip this slot and return to sleep.
4. **Atmospheric data** — power up the I²C sensors (BME280, LTR390), read,
   power down.
5. **GPS** — power up the ATGM336H, wait for a fix, sync the RTC to GPS time,
   power down.
6. **Send data** — configure the Si5351, enable output, clock out a WSPR (and
   optionally JS8) frame aligned to the 2-minute boundary, disable output.
7. Return to `STANDBY1` and reprogram the RTC alarm.

### Supercap energy budget

Two 7 F, 2.7 V Knowles supercapacitors in series produce a 3.5 F effective
capacitance at a 5.4 V max rail. Stored energy is `½ C V²`:

```
E_full   = ½ · 3.5 F · (5.4 V)² ≈ 51 J
```

The Si5351 is the limiting consumer on the lower end — its minimum supply is
2.5 V — so the useable window is constrained either by that floor or by the
3.3 V LDO dropout, whichever is hit first. Useable energy at the 3.3 V cutoff
is roughly:

```
E_usable = ½ · 3.5 F · (5.4² − 3.3²) ≈ 32 J
```

Since the two caps are in series, balancing or per-cap overvoltage protection
is required to keep one cap from absorbing all the panel current; this
constraint is reflected in the schematic.

## Telemetry (designed payload)

Each transmission is intended to carry:

- GPS latitude, longitude, altitude
- Barometric pressure, humidity, temperature
- Solar panel voltage, supercap voltage
- Charge/discharge state
- MCU uptime
- _(future)_ Visible-light intensity, UVA index

## MSPM0 Hardware Modules Used

The ELEC 327 final-project rubric awards credit for using MSPM0 hardware
peripherals beyond those covered in lab (TIMG/TIMA timer interrupts, PWM,
SPI TX). This project's headliners are **I²C** and **UART**:

| Module        | Status   | Role                                                                                       |
| ------------- | -------- | ------------------------------------------------------------------------------------------ |
| **UART** (×2) | Working  | UART0 = XDS-110 backchannel for `printf` debug; UART1 = NMEA stream from the ATGM336H GPS, ISR-driven into a single-slot mailbox. |
| **I²C**       | Working  | 400 kHz controller bus to the Si5351A. **Polling-mode controller** (see Engineering Choices). |
| **GPIO**      | Working  | Power gating for peripherals; PPS input from GPS; status LEDs.                             |
| **SYSCTL / Configuration NVM** | Working | Clock-tree configuration; NVM reconfigured to disable BSL invocation on the I²C SDA pin (see [Engineering Challenges](#engineering-challenges)). |
| **RTC**       | Planned  | Will wake the MCU from `STANDBY1` on a programmed interval.                                |
| **ADC**       | Planned  | Will read supercap and solar-panel voltage dividers for the power-policy check.            |

## Engineering Challenges

### Polling-mode I²C as a deliberate choice

The Si5351 driver uses **polling** rather than interrupt-driven I²C, even though
interrupts are the more idiomatic embedded pattern. Two reasons:

- **Simpler determinism for back-to-back register writes.** PLL and multisynth
  programming requires writing 9-byte register groups in a fixed order; the
  controller code never has anything else to do on this bus, so blocking on
  the FIFO/IDLE flags reads more clearly than juggling completion semaphores.
- **No latency advantage from interrupts here.** I²C transfers at 400 kHz are
  short relative to the radio framing windows and not on a hot path. The MCU
  has nothing more useful to do during a write than wait for it.

The GPS UART, by contrast, *is* interrupt-driven — bytes arrive
asynchronously at 9600 baud and need to be drained without blocking the main
loop. The pattern fit each peripheral is the deliberate one.

### The BSL bricking incident

Mid-bring-up the team added the **Configuration NVM** module in SysConfig to
disable the I²C SDA pin from triggering the MSPM0 Bootloader (BSL). The IDE
was still set to **"Erase main memory only,"** so the new NONMAIN boot
configuration was written over the old one without a prior erase. This
corrupted the NONMAIN sector, failed the strict CRC check, and **permanently
locked the Cortex-M0+ core**, throwing diagnostic `0x0004110A`.

Recovery required talking to the chip's underlying **Debug Access Port (DAP)**
directly, since the CPU core was unreachable:

1. **Project-less Debug session** in CCS Theia, started from the
   `targetConfigs` `MSPM0G3507.ccxml`.
2. **Show all cores** in the Run/Debug "THREADS" pane to reveal the hidden
   `CS_DAP_0` debug access port.
3. **Connect to `CS_DAP_0`** — it reports `HALTED`.
4. Run the **`MSPM0_FactoryReset_Manual`** mailbox script from CCS's Script
   Commands panel.
5. Press the LaunchPad **RST** button to force the chip to read its mailbox.
   Console confirms a mass-erase has cleared the corrupted NONMAIN sector.
6. Stop the debug session.

After the reset we set Project Properties → Debug → Flash Settings to
**Erase MAIN and NONMAIN memory** *and left it that way permanently*. A second
brick happened when the team flipped it back to "Erase main only" with the
NVM module still in SysConfig — same root cause, same lockout.

For a remote picoballoon that must boot reliably off a supercapacitor, the
permanent "erase both" workflow guarantees every flash leaves the chip in a
known state.

## Repository Structure

```
.
├── README.md
├── docs/                           # Project website (GitHub Pages source)
├── hardware/                       # KiCad project, fab files, footprints
│   ├── picoballoon-transmitter.kicad_sch
│   ├── picoballoon-transmitter.kicad_pcb
│   ├── fab/                        # Gerbers, drills, paste, job file
│   ├── amplifier-version/          # Variant with RF amp + filters populated (out of scope this revision)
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

## Hardware

### PCB design specifications

| Property             | Choice                          | Why                                                                        |
| -------------------- | ------------------------------- | -------------------------------------------------------------------------- |
| Layer count          | 2-layer with solid ground plane | Bottom layer is an uninterrupted ground plane for return paths.            |
| Thickness            | 0.8 mm                          | ~50% lighter than standard 1.6 mm — relevant for a flying payload.         |
| Capacitor dielectric | C0G / NP0 (0805)                | Zero temperature drift, essential at the −40 °C overnight altitude regime. |
| Inductor type        | Wire-wound ceramic core (Coilcraft 1206CS) | Higher Q than multilayer parts in the LC filter passband.                   |
| Trace width          | ~1.5 mm                         | Targets 50 Ω impedance on 0.8 mm FR4 for the RF section.                   |
| MCU logic            | 3.3 V GPIO                      | Native MSPM0 logic levels, compatible with the (future) CMOS RF switches.  |

## Build & Flash

Both firmware subprojects use **TI Code Composer Studio** (Theia-based; tested
with CCS 20.x and the **MSPM0 SDK 2.10.00.04** with the **ti-cgt-armllvm**
("ticlang") toolchain) and are imported as standard CCS projects.

### Hardware target

- TI **LP-MSPM0G3507** LaunchPad for bring-up, then the custom board.
- Programmer/debugger: the on-board **XDS-110** (USB-C on the LaunchPad).

### One-time setup

1. Install Code Composer Studio.
2. Inside CCS: **Help → Install MSPM0 SDK** and select 2.10.00.04 (or newer 2.x).
3. Clone this repo and import the desired subproject:
   **File → Import → CCS Projects** → select `ATGM336H UART/uart_echo_interrupts_standby`
   or `si5351_I2C_CCS`.

> **Important — flash settings.** Project Properties → Debug → Flash Settings
> must be set to **Erase MAIN and NONMAIN memory**, not "Erase main only,"
> because the SysConfig in this project includes a Configuration NVM module
> that updates NONMAIN. See
> [Engineering Challenges → BSL bricking incident](#the-bsl-bricking-incident)
> for the full story.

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

Original target: **~$20** per unit. Working estimate after final part selection:
roughly **mid-tens of dollars** per unit, before tariffs and shipping. Out-of-pocket
spend for the team was lower than that — the **MSPM0G3507** was provided by the
class, and Luke contributed parts from prior picoballoon work. The exact final
BOM total is still being tallied.

Order references:

- [Mouser cart](https://www.mouser.com/Tools/Project/Details?projectGuid=c7d26487-c172-4645-9b8e-ddc7e1da9bd4) — Si5351, TCXO, supercaps, sensors, RLCs, MOSFETs.
- Amazon orders — solar panels and GPS modules:
  [solar #1](https://www.amazon.com/gp/product/B0DHPCFJD6),
  [solar #2](https://www.amazon.com/gp/product/B0F1TS7FXX),
  [GPS](https://www.amazon.com/gp/product/B09LQDG1HY).

## Results

> **Status:** assembly and integration in progress. Metrics will land here as
> measurements come in.

- **Sleep current draw** (target < 10 µA in `STANDBY1`): _TBD_
- **GPS fix time, cold start**: _TBD_
- **Si5351 frequency accuracy on 20 m** (vs. SDR / counter): _TBD_
- **Transmit power into 50 Ω** (no amplifier): _TBD_
- **Bench WSPR reception** (loop-back to local SDR): _TBD_
- **First over-the-air WSPR reception logged on WSPRnet**: _TBD_
- **Source lines of code** (`cloc` over `ATGM336H UART/` and `si5351_I2C_CCS/`,
  excluding vendored `minmea` and CCS-generated files): _TBD_

## Future Work

- **Populate the RF amplifier and harmonic-suppression filter.** The current
  revision transmits at the Si5351's native drive level into a simple matching
  network. The committed amplifier design uses a **DMG2302** logic-gate buffer as
  a Class-D-style PA fed from the Si5351 outputs (~160 mW target out, ~75%
  efficiency simulated). The 5th-order Elliptic LPF then suppresses harmonics to
  roughly −43 dBc on 20 m, well inside the unattended-transmission requirement.
- **Implement the wake/TX state machine.** Tie together the existing GPS UART
  and Si5351 drivers, add the BME280/LTR390 I²C drivers, add an ADC sweep over
  the supercap and panel dividers, and gate behavior on the resulting energy
  budget.
- **WSPR encoder.** Add the encoded callsign + grid + power tone-sequence
  generator that drives the Si5351 frequency-shift helper.
- **Day/night power policy.** ADC-driven cadence: 2-frame transmissions in
  daylight, JS8-only at dusk, beacon-skip at night.
- **PPS-based time discipline.** Sub-second WSPR slot alignment without keeping
  the GPS module powered between transmissions.
- **Mechanical work.** Balloon envelope selection, payload enclosure, antenna
  (a quarter-wave wire works at 20 m), and pre-flight float testing.

## References

- [Traquito Tracker](https://traquito.github.io/) — open-source picoballoon design family used as the reference architecture.
- [Picoballoons by K9YO](https://sites.google.com/view/picoballoonsbyk9yo/transmitter) — battle-tested transmitter design notes.
- [WSPR Telemetry Protocol](https://qrp-labs.com/flights/s4#protocol) — how the WSPR callsign/grid fields are repurposed for telemetry.
- [WSPRnet](https://www.wsprnet.org/) — global reception reporting database.
- [FT8 library in C](https://github.com/kgoba/ft8_lib) — reference encoder for FT8/JS8 tone sequences.
- [JS8Call source](https://github.com/js8call/js8call/blob/main/JS8.cpp) — protocol reference.
- [minmea](https://github.com/kosma/minmea) — the MIT-licensed NMEA parser vendored in `ATGM336H UART/`.
- [Marki Microwave LC Filter Tool](https://markimicrowave.com/technical-resources/tools/lc-filter-design-tool/) — used to design the 5th-order Elliptic LPFs for 20 m and 10 m.
- Magnusson (2024–2025) — Farey-sequence rational-approximation routine adapted in `si5351_I2C_CCS/si5351lib.c` for computing PLL fractional dividers (MIT licensed).
