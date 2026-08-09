# ELEC 327 Picoballoon Tracker

A lightweight, solar-powered HF picoballoon tracker built from scratch for ELEC 327
(Digital Systems Laboratory) at Rice University, Spring 2026. The board is designed
to sleep on supercap power, wake on an RTC interval, acquire a GPS fix, sample its
environment, and transmit position and telemetry over **WSPR** and **JS8Call** on
the 20m amateur band — where a global network of receivers logs the signal and
reports it to public databases like [WSPRnet](https://www.wsprnet.org).

> **Project website:** —
> `https://justinsso.github.io/elec-327-pico-balloon-project/`

## Team

| Name              | GitHub |
| ----------------- | ------ |
| Ankit Burudgunte  | [@ankit-buru](https://github.com/ankit-buru) |
| Luke Ritter       | [@yspacedev](https://github.com/yspacedev) |
| Justin So         | [@justinsso](https://github.com/justinsso) |

Course: **ELEC 327 — Digital Systems Laboratory**, Rice University, Spring 2026
(Instructor: Caleb Kemere). [Final project assignment](https://elec327.github.io/final_project/).

---

## What it does

A picoballoon tracker is a small, solar-powered device carried by a latex- or mylar-based superpressure balloon that floats at altitude
for days to weeks. To be useful as an atmospheric tracker,
the payload has to be:

- **Small enough** that the balloon can lift it (target: 1-10 grams (with solar panels)).
- **Self-powered**, because there is no way to swap a battery in flight.
- **Transmission decodeable beneath the noise floor** so that a tiny antenna and milliwatt-class transmitter
  can be picked up by ground stations across the planet.

The board addresses all three. The MSPM0G3507 is the brain; supercaps charged
by a small solar panel power everything; an Si5351A clock generator synthesizes
precise RF tones for narrow-band digital modes (WSPR and JS8 (and more in the future)) that decode well
below the noise floor. The 20m amateur band gives long propagation paths
during daytime hours.

## System Overview

| Subsystem        | Component                          | Status            | Notes                                                                                  |
| ---------------- | ---------------------------------- | ----------------- | -------------------------------------------------------------------------------------- |
| Microcontroller  | TI MSPM0G3507                      | Working           | Custom PCB; flashed and reachable via SWD. State machine functional                    |
| GPS              | ATGM336H                           | Working           | NMEA 0183 over UART at 9600 8N1, parsed with `minmea`. PPS wired but unused.           |
| RF Synthesizer   | Si5351A                            | Working           | I²C driver with PLL math, Farey rational approximation, quadrature outputs, and PLL-only frequency-shift helpers for WSPR/JS8. |
| Reference clock  | 24 MHz TCXO (0.5 ppm)              | Working          | Si5351 reference. WSPR's ~1.5 Hz tone spacing at 14 MHz needs this stability.          |
| Energy storage   | ABRACON 5F 5.5v Supercapacitor     | Working          | ~75J total energy, 233mAh useable (from 5.5 to 2.7v) |
| Power source     | Polycrystalline solar panel        | Working          | 4-6 cells in series (6 for use without MPPT boost converter) superglued to a 3D printed frame|
| Sensors          | BME280, LTR390                     | Working          | On the I²C bus. BME280 driver working, LTR390 not placed currently since it was not in stock at the time of assembly|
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
transmissions, and a ~$20 BOM target. Reality after reevaluation:
TODO: revise this

- **RF amp + filters out of scope.** Designs (DMG2302 class E or buffer-gate amp + 5th-order
  Elliptic LPFs for 20 m and 10 m) and Marki Microwave simulations are committed to
  the repo, but neither was populated on this revision to keep the bring-up surface
  small. The Si5351 drives the antenna directly like the Traquito tracker.
- **Power path simplified** The original plans included a complicated balancing system for handling the two supercapacitors and some additional high side switches. Using a series 5.5v supercapacitor module, we were able to remove the balancer, and reduce the number of switches to 3 plus one more for some (now unneeded) power path management.

## Radio Protocols

- **WSPR** (Weak Signal Propagation Reporter) — 2-minute frames carrying
  callsign + 4-character grid + power. Decodable at extremely low SNR; reception
  reports are aggregated worldwide on [WSPRnet](https://www.wsprnet.org). Uses
  the [QRP Labs S-4 WSPR-style telemetry encoding](https://qrp-labs.com/flights/s4#protocol)
  to pack altitude, temperature, and battery voltage into the otherwise-free
  callsign/grid fields.
- **JS8Call** — keyboard-to-keyboard messaging built on top of FT8's tone
  alphabet. Carries richer telemetry packets than WSPR can fit.

Transmit band: **20 m (~14 MHz)**.

## Power Architecture (intended flow)

The board is *designed* for perpetual solar-powered flight with no battery
replacement. The flow below is the intended state machine; integration in
firmware is future work for this revision.

1. Solar panel charges the supercapacitor.
2. The MCU sits in `STANDBY1` between transmit windows and periodically checks whether it is near a transmit window.
3. **Check power** — ADC reads the supercap and panel voltage dividers; if
   energy is below threshold, skip this slot and return to sleep.
4. **GPS** — power up the ATGM336H, wait for a fix, sync the RTC to GPS time,
   power down.
5. **Atmospheric data** — power up the I²C sensors (BME280), read,
   power down.
7. **Send data** — configure the Si5351, enable output, clock out a WSPR (and
   optionally JS8) frame aligned to the 2-minute boundary, disable output.
8. Return to `STANDBY1` and reprogram the alarm.

### Supercap energy budget

A 5.5v 5F supercapacitor holds 76J in theory, but since our system only operates at voltages
above 2.7v (the minimum voltage required for GPS acquisition) and uses a linear regulator to 
drop the voltage from the capacitor to the components, a proxy for useable energy is better measured in mAs (milliamp-seconds)

```
Q_full   = (5.5v-2.7v)*5F = 14000mAs
```

## Telemetry (designed payload)

Transmissions is intended to carry:

- GPS latitude, longitude, altitude
- Barometric pressure, humidity, temperature
- Solar panel voltage, supercap voltage
- Charge/discharge state
- MCU uptime
- _(future)_ Visible-light intensity, UVA index

## MSPM0 Hardware Modules Used

The ELEC 327 final-project rubric awards credit for using MSPM0 hardware
peripherals beyond those covered in lab (TIMG/TIMA timer interrupts, PWM,
SPI TX). This project's headliners are **RTC** and **UART**:

| Module        | Status   | Role                                                                                       |
| ------------- | -------- | ------------------------------------------------------------------------------------------ |
| **UART** (×2) | Working  | UART0 = XDS-110 backchannel for `printf` debug; UART1 = NMEA stream from the ATGM336H GPS, ISR-driven into a single-slot mailbox. |
| **Bit-banged I²C**       | Working  | 50 kHz controller bus to the Si5351A. **Polling-mode bit-banged controller** (see Engineering Choices). |
| **GPIO**      | Working  | Power gating for peripherals; PPS input from GPS; status LEDs.                             |
| **SYSCTL / Configuration NVM** | Working | Clock-tree configuration; NVM reconfigured to disable BSL invocation on the I²C SDA pin (see [Engineering Challenges](#engineering-challenges)). |
| **RTC**       | Working  | Will wake the MCU from `STANDBY1` on a programmed interval.                                |
| **ADC**       | Working  | Will read supercap and solar-panel voltage dividers for the power-policy check.            |

## Engineering Challenges

### Polling-mode bit-banged I²C as a deliberate choice

Previously, the project used polling with the hardware I2C module, but we ran into problems with reliability.
Polling was originally chosen over interrupts since our I2C writes were sparse and an interrupt-based system would require implementing 
a queue, a simple scheduler, a way to change the microcontroller's default sleep state temporarily, and a few flags. It wouldn't be that hard,
but the power savings would be miniscule since transferring 9 bytes (for example to set the PLL registers on the Si5351) takes 1.6ms at 50kHz clock speed.
Assuming the core draws 4mA while running, the energy used is 6.4uJ. These transfers also only happen at very low rates (on the order of 10Hz at most). 
Since polling provided no benefits to bitbanging since I2C is a synchronous protocol (so we didn't have to disable interrupts),
we decided to use a library originally authored by cnlohr that implements the I2C protocol in software. Everything is constant-time
and we don't have to worry about the possibility of the processor hanging if the I2C peripheral gets into an undefined state.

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
├── si5351_I2C_CCS/                 # Si5351 driver subproject (CCS)
|   ├── si5351lib.h                 # Public driver API
|   ├── si5351lib.c                 # Driver impl: I²C transfers, PLL/multisynth math,
|   │                               # Farey-sequence rational approximation, quadrature
|   │                               # output, WSPR/JS8 frequency-change helpers
|   ├── si5351.syscfg               # I²C1 on PA17/PA18, 400 kHz
|   └── si5351_workspace.theia-workspace
└── src/
    ├── main.c                      # Initialization and main state machine
    ├── si5351lib.c                 # Driver impl: I²C transfers, PLL/multisynth math,
    │                               # Farey-sequence rational approximation, quadrature
    │                               # output, WSPR/JS8 frequency-change helpers
    ├── si5351.syscfg               # I²C1 on PA17/PA18, 400 kHz
    └── si5351_workspace.theia-workspace
TODO: list all files (this should be done by LLM if necessary)
```

## Hardware

### PCB design specifications

| Property             | Choice                          | Why                                                                        |
| -------------------- | ------------------------------- | -------------------------------------------------------------------------- |
| Layer count          | 2-layer with solid ground plane | Both layers have ground planes with vias placed to optimize return paths            |
| Thickness            | 1.6 mm                          | Standard JLCPCB PCB thickness. We may make it lighter in the future        |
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
  [BME280 breakout for sensor harvesting](https://www.amazon.com/gp/product/B0DHPCFJD6),
  [solar cells (fragile!)](https://www.amazon.com/gp/product/B0F1TS7FXX),
  [GPS breakout for module harvesting](https://www.amazon.com/gp/product/B09LQDG1HY).

## Results

> **Status:** assembly and integration in progress. Metrics will land here as
> measurements come in.

- **Sleep current draw** (target < 10 µA in `STANDBY1`): _TBD_
- **GPS fix time, cold start**: less than 60 seconds
- **Si5351 frequency accuracy on 20 m** (vs. SDR / counter): within ~20Hz of target
- **Transmit power into 50 Ω** (no amplifier): _TBD_
- **Bench WSPR reception** (loop-back to local SDR): Working
- **First over-the-air WSPR reception logged on WSPRnet**: Working
- **Source lines of code** (`cloc` over `ATGM336H UART/` and `si5351_I2C_CCS/`,
  excluding vendored `minmea` and CCS-generated files): _TBD_

## Future Work

- **Populate the RF amplifier and harmonic-suppression filter.** The current
  revision transmits at the Si5351's native drive level into a simple matching
  network. The committed amplifier design uses a **DMG2302** logic-gate buffer as
  a Class-E-style PA fed from the Si5351 outputs (~160 mW target out, ~75%
  efficiency simulated). The 5th-order Elliptic LPF then suppresses harmonics to
  roughly −43 dBc on 20 m, well inside the unattended-transmission requirement.
- 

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
