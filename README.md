# elec-327-pico-balloon-project

A lightweight, solar-powered HF picoballoon tracker built from scratch for ELEC 327 at Rice University. The board transmits GPS telemetry and sensor data via WSPR, FT8, and JS8Call on the 20m and 10m amateur radio bands, leveraging the global network of amateur radio receivers to track the balloon's flight.

## Team

- [@justinsso](https://github.com/justinsso)
- [@b0nkit](https://github.com/b0nkit)
- [@yspacedev](https://github.com/yspacedev)

## System Overview

| Subsystem | Component | Notes |
|---|---|---|
| Microcontroller | TI MSPM0G3507 | Ultra-low power; drives all peripherals |
| GPS | ATGM336H | Provides position fix and time sync |
| RF Synthesizer | Si5351A | Generates WSPR/FT8/JS8Call signals on 20m & 10m |
| Reference Clock | 25 MHz TCXO (0.5 ppm) | Frequency stability for accurate radio modes |
| RF Amplifier | Class E (DMG2302UK MOSFET) | ~mW output; high efficiency switching amp |
| RF Filters | 5th-order elliptic LC | Harmonics suppressed to −43 dBc on 20m and 10m |
| Energy Storage | 2× Knowles 7F / 2.7V supercaps | Series config for higher voltage headroom |
| Power Source | Polycrystalline solar panels | Direct connection with zener overvoltage protection |
| Sensors | BME280 | Temperature, pressure, humidity |

## Radio Protocols

- **WSPR** — Weak Signal Propagation Reporter; 2-minute frames, automatically decoded and logged to [WSPRnet](https://www.wsprnet.org) by stations worldwide
- **FT8** — High-sensitivity FSK mode for telemetry
- **JS8Call** — Extended messaging on top of FT8; used for richer telemetry packets

Transmit bands: **20m (~14 MHz)** and **10m (~28 MHz)**

## Power Architecture

The board is designed for perpetual solar-powered flight with no battery replacement:

- Solar panels charge two supercapacitors directly
- Bottom supercap (~2.7V) powers the low-power MCU, GPS backup, and sensors
- Both supercaps in series (~5.4V) power the Si5351 and Class E PA during transmit
- MCU sleeps between transmit windows; GPS used for scheduled wake-ups via RTC

## Telemetry

Each transmission includes:
- GPS latitude, longitude, altitude
- Barometric pressure
- Temperature
- Solar panel voltage
- Supercap voltage
- Uptime

## BOM & Cost

Target BOM cost: **~$20**

Key parts:
- [Mouser Cart](https://www.mouser.com/Tools/Project/Share?AccessID=5d677285a6)
- [Amazon Cart](https://www.amazon.com/cart/smart-wagon?newItems=13fe82f1-042d-4d15-b689-4eb8626364ee,1&ref_=sw_refresh)

## Timeline

| Week | Dates | Goals |
|---|---|---|
| 1 | Apr 6–12 | PCB schematics finalized |
| 2 | Apr 13–19 | Firmware development, I2C drivers |
| 3 | Apr 20–26 | PCBs arrive, soldering, assembly |
| 4 | Apr 27–May 3 | Integration testing |
| Final | May 4–5 | Project submission |

## References

- [Traquito Tracker](https://traquito.github.io/)
- [Si5351 Library](https://github.com/etherkit/Si5351Arduino)
- [FT8 Library in C](https://github.com/kgoba/ft8_lib)
- [WSPR Telemetry Protocol](https://qrp-labs.com/flights/s4#protocol)
- [Picoballoons by K9YO](https://sites.google.com/view/picoballoonsbyk9yo/transmitter)
- [LC Filter Design Tool](https://markimicrowave.com/technical-resources/tools/lc-filter-design-tool/)

