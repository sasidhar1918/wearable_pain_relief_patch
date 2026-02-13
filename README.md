# Wearable Pain Relief Patch (RELAXIPAD)

⚠️ **Status: Work in Progress (Incomplete Prototype)** *This project is currently under development. The code and schematics are in the testing phase and are not yet intended for medical use.*

## Project Overview
RELAXIPAD is a smart wearable heating patch designed to provide targeted pain relief. The system consists of a wearable patch and a companion watch-style controller to monitor and regulate heat levels for therapeutic purposes.

## Repository Structure
- **codes/**
  - `PatchCode/`: Arduino sketch for the heating patch hardware.
  - `WatchCode/`: Arduino sketch for the wearable controller/watch.
- **schematics/**: Circuit diagrams for both the Patch and the Watch.
- **docs/**: 
  - `SmartHeatingPatchReport.pdf`: Detailed project documentation.
  - `RELAXIPAD(Poster).pdf`: Project presentation poster.

## Features (Planned/Current)
- [ ] Adjustable temperature control via wearable watch.
- [ ] Real-time monitoring of patch status.
- [ ] Integrated safety cut-off mechanisms.
- [ ] Portable design for mobility.

## Hardware Requirements
*Based on the current schematics, you will need:*
- Arduino / Microcontroller (compatible with .ino files provided)
- Heating elements (NTC/Heating pad)
- Temperature sensors
- OLED/LCD Display (for the Watch component)
- Bluetooth/Wireless modules for communication between Watch and Patch

## How to Use (Development Setup)
1. **Hardware:** Assemble the circuits as shown in the `schematics/` folder.
2. **Software:** - Open `codes/PatchCode/PatchCode.ino` in the Arduino IDE and upload it to the patch controller.
   - Open `codes/WatchCode/WatchCode.ino` and upload it to the watch controller.
3. **Reference:** Consult `docs/SmartHeatingPatchReport.pdf` for calibration steps.

## Future To-Do List
- [ ] Optimize battery consumption for long-term wear.
- [ ] Finalize the communication protocol between watch and patch.
- [ ] Conduct thermal safety testing.

## Author
**Sasidhar** ([@sasidhar1918](https://github.com/sasidhar1918))

---
*Disclaimer: This is a student/research project and should not be used as a substitute for professional medical devices.*
