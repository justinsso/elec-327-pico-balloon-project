# elec-327-pico-balloon-project

A lightweight, solar-powered HF picoballoon tracker built from scratch for ELEC 327 at Rice University. The board transmits GPS telemetry and sensor data via WSPR and JS8Call on the 20m amateur radio bands, leveraging a global network of amateur radio receivers to track the balloon's flight.

## Team

- [@justinsso](https://github.com/justinsso)
- [@b0nkit](https://github.com/b0nkit)
- [@yspacedev](https://github.com/yspacedev)

## System Overview

| Subsystem | Component | Notes |
|---|---|---|
| Microcontroller | TI MSPM0G3507 | Ultra-low power; drives all peripherals |
| GPS | ATGM336H | Provides position fix and time sync |
| RF Synthesizer | Si5351A | Generates WSPR/JS8Call signals on 20m |
| Reference Clock | 25 MHz TCXO (0.5 ppm) | Frequency stability for accurate radio modes |
| RF Amplifier | Using buffer gates as amplifiers | 160mW output; 75% efficiency (unimplemented for now) |
| RF Filters | 4th-order inverse chebyshev LC | Harmonics suppressed to −43 dB below carrier on 20m (unimplemented for now)|
| Energy Storage | 1x Abracon 5F 5.5v supercap | 48J of useable energy (5.5v to 3.3v) |
| Power Source | Polycrystalline solar panels | Connected through boost converter for MPPT and configuration flexibility |
| Sensors | BME280, LTR390 | Temperature, pressure, humidity, ambient light, UVA |

## Radio Protocols

- **WSPR** — Weak Signal Propagation Reporter; 2-minute frames, automatically decoded and logged to [WSPRnet](https://www.wsprnet.org) by stations worldwide
- **JS8Call** — Extended messaging on top of FT8; used for richer telemetry packets

Transmit band: **20m (~14 MHz)**

## Power Architecture

The board is designed for perpetual solar-powered flight with no battery replacement:

- Solar panels charge one supercap through a boost converter
- Supercap powers MCU during low power mode, and MCU gates power to sensors, GPS, and Si5351-based transmitter
- MCU sleeps between transmit windows and is woken through RTC
- On wakeup: powers GPS and waits for fix indicated by presence of PPS signal
- If fix occurs before WSPR time, transmit WSPR this time, otherwise wait for next 2 minute interval
- Once fix is acquired, MCU reads relevant GPS data (position, velocity, time) (should data be averaged?) and turns GPS module off, synchronize RTC with GPS time
- Turn on sensors and read data, afterwards, turn off
- construct WSPR tone sequence, turn on transmitter and begin transmission at correct time
- 2nd/3rd transmission (medium power: just transmit JS8, full power: 2nd WSPR packet and JS8, low power: no transmission) (figure out power policy for night vs day)
- After transmissions are finished, turn off transmitter and go back to sleep (STANDBY1)

## Telemetry

Each transmission includes:
- GPS latitude, longitude, altitude
- Barometric pressure
- Humidity
- Temperature
- Solar panel voltage
- Supercap voltage
- power status (charging, discharging)
- Uptime
- Visible light level (future)
- UVA level (future)

## BOM & Cost

Target BOM cost: **~$20** (currently $14 from Mouser + 4 for PCB + sensor cost)

Key parts:
- [Mouser Cart](https://www.mouser.com/Tools/Project/Details?projectGUID=c7d26487-c172-4645-9b8e-ddc7e1da9bd4)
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
- [FT8 Library in C](https://github.com/kgoba/ft8_lib)
- [WSPR Telemetry Protocol](https://qrp-labs.com/flights/s4#protocol)
- [Picoballoons by K9YO](https://sites.google.com/view/picoballoonsbyk9yo/transmitter)
- [LC Filter Design Tool](https://markimicrowave.com/technical-resources/tools/lc-filter-design-tool/)
- [NMEA Parser](https://github.com/kosma/minmea)
- [JS8 Code](https://github.com/js8call/js8call/blob/main/JS8.cpp)

