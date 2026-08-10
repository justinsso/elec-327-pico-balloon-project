# FemtoTrak - ELEC 327 Picoballoon Tracker
> **Project website:** —
> `https://justinsso.github.io/elec-327-pico-balloon-project/`
## Directory Guide
- 'src' is the CCS project containing all the code flashed onto the PCB. If cloning to work in CCS, clone the whole repo - 'src' doesn't have its own .theia file.
- 'hardware' contains the Kicad files. 
- 'docs' is the website code.

Note: project was built with CCS 20.4.1. 

## Project Summary
A lightweight, solar-powered picoballoon tracker built from scratch for ELEC 327
(Digital Systems Laboratory) at Rice University, Spring 2026. We called it the FemtoTrak because if Picoballoons are good, anything Femto must be better. The board is designed
to transmit position and telemetry over **WSPR** on the 20m and 10m amateur bands — 
where a global network of receivers logs the signal and
reports it to public databases like [WSPRnet](https://www.wsprnet.org).

## Team

| Name              | GitHub |
| ----------------- | ------ |
| Ankit Burudgunte  | [@ankit-buru](https://github.com/ankit-buru) |
| Luke Ritter       | [@yspacedev](https://github.com/yspacedev) |
| Justin So         | [@justinsso](https://github.com/justinsso) |

Course: **ELEC 327 — Digital Systems Laboratory**, Rice University, Spring 2026
(Instructor: Caleb Kemere). [Final project assignment](https://elec327.github.io/final_project/).

## BSL Fix 
Follow this if the project unexpectedly won't flash.
### Issue
One of our I2C pins is the same as the BSL pin on the MSPM0 pinout. This causes problems flashing to the board and especially with restarting after a power cycle. You’ll get red error messages when trying to debug or flash even when everything is wired up correctly. At one point, that was fixed, but the MCU wasn’t restarting execution after a power cycle. Following the steps below resolves the issue.

### Factory Reset
Before you start, disconnect the NRST wire from the PCB. You’ll have to put it back later. Make sure you have a male-male wire. 
1. Start a Project-less Debug Session: In the CCS, expand the targetConfigs folder, right-click your MSPM0G3507.ccxml file, and select Start Project-less Debug.
2. Reveal the Hidden DAP: In the Run and Debug "THREADS" pane, right-click the locked CORTEX_M0P core and select Show all cores.
Connected to the DAP: Right-click the newly revealed CS_DAP_0 and select Connect Target. It should show a HALTED state.
3. Trigger the Mailbox Script: From the ‘Script’ commands panel (top options, to the right of the screen), execute the MSPM0_FactoryReset_Manual script. May need to hover over a previous item under Scripts.
4. Hardware Reboot: The output terminal will say ‘press reset button’ pr something similar. On the PCB, the NSRT pin and one GND pin are free. Touch your male-male wire to the GND pin first, then short the NSRT to GND. That’s the equivalent of pressing the reset button on the PCB. It should result in the terminal printing ‘connection reset.’ or something similar. 
5. Terminate Session: Click the red Stop button to disconnect.
You can reconnect the NRST wire.

### Fixing the Project Settings
With the chip wiped clean, we set up the IDE to properly write the new boot settings.
1. SysConfig Setup: Ensure the Configuration NVM module was active and "Enable BSL Invoke Pin Check" was explicitly unchecked. (Note: not sure which checkbox exactly this refers to - these instructions were written and then updated much later. But the existing SysConfig settings work with these instructions.)
2. IDE Flash Settings: Right click the ‘src’ project, go to Properties (at the bottom) -> Debug (on the right) -> Flash Settings and change the Erase Options to Erase MAIN and NONMAIN memory.
3. The First Flash: Try debugging/flashing. That and function after power-cycling should work now. You have to keep these project settings; they should be saveable. 

---


