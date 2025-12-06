# ALIF Ethos-U NPU - MNIST Inference Demo

MNIST digit recognition demo for the **Alif Ensemble E8 DevKit** featuring Ethos-U NPU acceleration, UART debug output, and RGB LED status indicators.

## Overview

This project demonstrates machine learning inference on the Alif Ensemble E8 microcontroller using the ARM Ethos-U NPU. It runs MNIST digit classification and outputs results via UART with visual LED feedback.

### Features

- **MNIST Inference**: Classifies handwritten digits (0-9) using a TFLite model
- **Ethos-U NPU**: Hardware-accelerated neural network inference
- **UART Debug Output**: Real-time inference results via UART2 (115200 baud)
- **RGB LED Indicators**:
  - White flash: Startup
  - Blue: Processing inference
  - Green blink: Correct prediction
  - Red blink: Incorrect prediction
  - Binary display: Shows predicted digit on RGB (R=bit0, G=bit1, B=bit2)
- **Heartbeat**: Blue LED blinks every second when idle

## Hardware Requirements

- **Alif DK-E8 Board** (Ensemble E8 - AE822FA0E5597LS0)
- **USB-C Cable** - For JLink programming (PRG USB port)
- **USB-TTL Converter** (1.8V logic level) - For UART debug output

### UART Connection (External USB-TTL)

Due to potential SW4 switch soldering issues on some boards, use an external USB-TTL converter:

| USB-TTL Pin | J8 Header Pin | Signal |
|-------------|---------------|--------|
| GND | Pin 1 | Ground |
| TXD | Pin 12 | P1_1 (UART2_TX) |
| RXD | Pin 14 | P1_0 (UART2_RX) |

**Important**: Use a 1.8V logic level USB-TTL converter!

#### J8 Header Pin Layout
```
    J8 Header (2x20, looking down at board)

    Pin 2   Pin 1  <-- GND
    Pin 4   Pin 3
    Pin 6   Pin 5
    Pin 8   Pin 7
    Pin 10  Pin 9
    Pin 12  Pin 11 <-- UART pins
    Pin 14  Pin 13
    ...     ...
```

## Software Requirements

### 1. ARM GCC Toolchain
```bash
# macOS (Homebrew)
brew install arm-none-eabi-gcc

# Verify
arm-none-eabi-gcc --version
```

### 2. CMSIS Toolbox
Download from [ARM CMSIS-Toolbox Releases](https://github.com/Open-CMSIS-Pack/cmsis-toolbox/releases)

```bash
# Verify
~/cmsis-toolbox/bin/cbuild --version
```

### 3. SEGGER JLink
Download from [SEGGER Downloads](https://www.segger.com/downloads/jlink/)

```bash
# Verify
JLinkExe --version
```

## Building

```bash
# Clean and build
rm -rf out/ tmp/
~/cmsis-toolbox/bin/cbuild alif.csolution.yml -c blinky.debug+E8-HE
```

Expected output:
```
Building context: "blinky.debug+E8-HE"
...
Build summary: 1 succeeded, 0 failed
```

## Flashing

### Using JLink Script
```bash
JLinkExe -device Cortex-M55 -if SWD -speed 4000 -autoconnect 1 -CommandFile flash_mnist.jlink
```

### JLink Script Contents (flash_mnist.jlink)
```
r
h
loadfile /path/to/out/blinky/E8-HE/debug/blinky.elf
SetPC 0x800007C0
w4 0xE000ED08 0x80000000
g
exit
```

## Serial Monitor

### Finding the Correct Baud Rate

Use the included baud rate scanner script:

```bash
./scan_baud.sh
```

Or connect manually:
```bash
screen /dev/cu.usbserial-XXXX 115200
```

**Note**: If you see garbled output, the baud rate may need adjustment. The `scan_baud.sh` script helps find the correct rate.

### Expected UART Output
```
========================================
  MNIST NPU - Alif E8
========================================
[SYS] Board initialized
[SYS] UART2 @ 115200
[LED] RGB initialized
[LED] Startup
[MODEL] Size: 14336 bytes
[MODEL] Test digit: 7
[TEST] Running 10 tests...

--- Test 1/10 ---
[INF] Scores: 0:-50 1:-50 2:-50 3:-50 4:-50 5:-50 6:-50 7:100 8:-50 9:-50
[RES] Pred:7 Exp:7 -> PASS

...

========================================
  RESULTS: 10/10 passed
========================================
[SYS] All PASSED - Green LED
[SYS] Heartbeat started
[HB] 10
[HB] 20
```

## Project Structure

```
alif_project/
├── blinky/
│   ├── main.c              # Main application code
│   ├── mnist_model_data.h  # TFLite model (14KB, quantized INT8)
│   └── test_data.h         # Test image (digit 7, 28x28 INT8)
├── device/                 # Device configuration files
├── flash_mnist.jlink       # JLink flash script
├── scan_baud.sh           # Baud rate scanner utility
├── alif.csolution.yml     # CMSIS solution file
└── README.md
```

## Code Overview

### Main Components

1. **UART Driver** (`main.c:44-88`)
   - UART2 at 115200 baud (100MHz clock source)
   - Interrupt-driven TX with callback

2. **LED Control** (`main.c:106-183`)
   - RGB LED initialization and control
   - Status indication patterns

3. **Inference Engine** (`main.c:185-208`)
   - Placeholder for TFLite Micro integration
   - Currently returns mock results for testing

4. **Main Loop** (`main.c:210-302`)
   - Runs 10 inference tests
   - Displays results via UART and LEDs
   - Heartbeat indicator when complete

### Memory Configuration

| Region | Address | Size | Usage |
|--------|---------|------|-------|
| ITCM | 0x00000000 | 256 KB | Fast code execution |
| DTCM | 0x20000000 | 256 KB | Fast data access |
| MRAM | 0x80000000 | 2 MB | Main code storage |
| SRAM0 | 0x02000000 | 4 MB | General SRAM |
| SRAM1 | 0x08000000 | 4 MB | General SRAM |

## Troubleshooting

### JLink Cannot Connect
- Ensure **PRG USB** port is connected (not DBG USB)
- Press RESET button on the board
- Close other applications using JLink

### No UART Output
- Check wiring: GND, TXD->Pin12, RXD->Pin14
- Verify USB-TTL is 1.8V logic level
- Try different baud rates using `scan_baud.sh`
- Ensure voltage jumper on USB-TTL is set to 1.8V

### Garbled UART Output
- Baud rate mismatch - run `scan_baud.sh` to find correct rate
- Check UART clock source in `RTE_Device.h` (100MHz vs 38.4MHz)

### LED Not Blinking
- Verify JLink script path is correct
- Check that VTOR is set to 0x80000000
- Ensure `board_pins_config()` returns 0

### Build Fails
- Ensure CMSIS-Toolbox is installed
- Verify ARM GCC toolchain is in PATH
- Check that Alif Ensemble pack is downloaded

## Board Information

| Specification | Value |
|--------------|-------|
| MCU | Alif Ensemble E8 (AE822FA0E5597LS0) |
| Package | BGA194 |
| Cores | Dual Cortex-M55 (M55_HE + M55_HP) |
| NPU | Ethos-U55 |
| MRAM | 5.5 MB |
| SRAM | 9.75 MB |
| On-board Debugger | JLink-OB E1 |

## References

- [Alif Semiconductor](https://alifsemi.com/)
- [Alif VSCode Template](https://github.com/alifsemi/alif_vscode-template)
- [ARM Ethos-U](https://www.arm.com/products/silicon-ip-cpu/ethos/ethos-u55)
- [SEGGER JLink](https://www.segger.com/products/debug-probes/j-link/)
- [ARM CMSIS](https://www.arm.com/cmsis)

## License

This project is provided for educational and development purposes.
