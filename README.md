# STM32WL55 REYAX LoRa Transmitter

A simplified STM32WL55JCI6 application that reads resistance from a Wheatstone bridge sensor via ADC and transmits the data wirelessly to an Arduino UNO via a REYAX RYLR896 LoRa module.

## Overview

This project is based on the STM32CubeWL SubGHz_Phy_PingPong example, simplified to:
- Read ADC values from a Wheatstone bridge + op-amp circuit
- Convert ADC readings to resistance values
- Transmit resistance data in REYAX frame format via LoRa
- Receive data on Arduino UNO connected to RYLR896 module

## Hardware Setup

### STM32WL55JCI6 (NUCLEO-WL55JC1)
- **MCU**: STM32WL55JCI6 (915 MHz)
- **Flash**: 256 KB
- **RAM**: 64 KB
- **ADC Pin**: PA0 (ADC1_IN0) - configurable
- **LoRa Configuration**:
  - Frequency: 915 MHz
  - Spreading Factor: SF7
  - Bandwidth: 125 kHz
  - Coding Rate: 4/5
  - Preamble: 4 symbols
  - IQ Inversion: OFF

### Sensor Circuit
- **Wheatstone Bridge**: Sensor patch acts as Rsense
- **Op-Amp**: Amplifies bridge differential voltage
- **ADC Input**: Op-amp output feeds into PA0

### Arduino UNO + REYAX RYLR896
- **Connection**: SoftwareSerial on D2/D3 at 9600 baud
- **Configuration**:
  ```
  AT+BAND=915000000
  AT+PARAMETER=7,7,1,4
  AT+NETWORKID=0
  AT+MODE=0
  AT+ADDRESS=51
  ```

## Project Structure

```
SubGHz_Phy_PingPong_DualCore/
├── CM4/                          # Cortex-M4 core (main application)
│   ├── SubGHz_Phy/App/
│   │   └── subghz_phy_app.c     # Main application code
│   └── Core/
│       ├── Src/
│       │   ├── main.c
│       │   └── stm32wlxx_hal_msp.c  # ADC MSP initialization
│       └── Inc/
├── CM0PLUS/                      # Cortex-M0+ core (radio handling)
└── README.md                     # This file
```

## Features

- **One-way transmission**: STM32 → REYAX → Arduino (no RX needed)
- **Periodic transmission**: Sends data every 2 seconds
- **REYAX frame format**: Compatible with RYLR896 AT firmware
- **ADC reading**: 12-bit ADC with averaging (4 samples)
- **Resistance conversion**: Calibrated conversion from ADC to ohms
- **Simplified codebase**: Removed all PingPong master/slave logic

## Configuration

### ADC Settings
Located in `CM4/SubGHz_Phy/App/subghz_phy_app.c`:

```c
#define ADC_SAMPLES                   4       /* Number of samples for averaging */
#define ADC_RESOLUTION               4095    /* 12-bit ADC */
#define ADC_VREF_MV                  3300    /* Reference voltage */
```

### Calibration Parameters
For Wheatstone bridge + op-amp setup:

```c
#define RESISTANCE_SCALE_FACTOR       1.6f   /* Ω per ADC count (CALIBRATE THIS!) */
#define ADC_OFFSET                   0      /* ADC offset (CALIBRATE THIS!) */
#define RESISTANCE_MIN_OHMS          0      /* Minimum expected resistance */
#define RESISTANCE_MAX_OHMS          99999   /* Maximum expected resistance */
```

### Transmission Settings
```c
#define TX_PERIOD_MS                  2000   /* Transmission interval (2 seconds) */
#define REYAX_DST_ADDR                51     /* RYLR896 receiver address */
#define REYAX_SRC_ADDR                1      /* STM32 source address */
```

## Calibration Instructions

### Two-Point Calibration Method

1. **Measure at known resistance #1**:
   - Apply known resistance to sensor (e.g., R_min = 1000Ω)
   - Note ADC value from serial output (e.g., ADC_min = 500)

2. **Measure at known resistance #2**:
   - Apply another known resistance (e.g., R_max = 5000Ω)
   - Note ADC value (e.g., ADC_max = 3000)

3. **Calculate constants**:
   ```
   SCALE_FACTOR = (R_max - R_min) / (ADC_max - ADC_min)
   ADC_OFFSET = ADC_min - (R_min / SCALE_FACTOR)
   ```

4. **Update code**:
   - Edit `RESISTANCE_SCALE_FACTOR` and `ADC_OFFSET` in `subghz_phy_app.c`
   - Rebuild and flash

### Example Calibration
If ADC=500 at R=1000Ω and ADC=3000 at R=5000Ω:
- `SCALE_FACTOR = (5000-1000)/(3000-500) = 1.6`
- `ADC_OFFSET = 500 - (1000/1.6) = -125` (or 0 if bridge balanced)

## Building and Flashing

### Prerequisites
- STM32CubeIDE or compatible IDE
- STM32CubeWL HAL libraries
- ST-Link programmer

### Build Steps
1. Open project in STM32CubeIDE
2. Build both CM0PLUS and CM4 projects
3. Flash both cores to the board

### Using STM32CubeIDE
1. Import existing project: `File → Import → Existing Projects into Workspace`
2. Select project directory
3. Build: `Project → Build All`
4. Flash: `Run → Debug` (or press F11)

## Data Format

### REYAX Frame Structure
```
Byte 0-1: Destination Address (LSB, MSB) = 0x33, 0x00 (51)
Byte 2-3: Source Address (LSB, MSB) = 0x01, 0x00 (1)
Byte 4:   Payload Length (N)
Byte 5-N: Payload data (ASCII string)
```

### Transmission Payload
Format: `"R####"` where `####` is the resistance in ohms (4 digits, zero-padded)

Example: `"R1234"` = 1234 ohms

### Arduino Serial Output
When received, Arduino serial monitor shows:
```
+RCV=1,5,R1234,<rssi>,<snr>
```
Where:
- `1` = source address
- `5` = payload length
- `R1234` = resistance value
- `<rssi>` = received signal strength
- `<snr>` = signal-to-noise ratio

## Serial Debug Output

The STM32 outputs debug information via UART:
- ADC initialization status
- ADC raw value and converted resistance
- Transmission status
- Radio configuration

## Troubleshooting

### No data received on Arduino
1. Check REYAX module configuration matches STM32 settings
2. Verify both devices are on same frequency (915 MHz)
3. Check antenna connections
4. Verify REYAX address is set to 51

### Incorrect resistance values
1. Recalibrate using two-point method
2. Check ADC pin connection (PA0)
3. Verify op-amp output is within 0-3.3V range
4. Check bridge balance and op-amp gain

### ADC reading zero or stuck
1. Verify PA0 is connected to op-amp output
2. Check ADC initialization in serial output
3. Verify sensor circuit is powered
4. Check for short circuits

## Code Modifications

### Change ADC Pin
1. Edit `HAL_ADC_MspInit()` in `stm32wlxx_hal_msp.c`
2. Change GPIO pin and ADC channel in `ADC_Init_Sensor()`

### Change Transmission Rate
Edit `TX_PERIOD_MS` in `subghz_phy_app.c`

### Change Payload Format
Modify `TransmitSensorData()` function to format data differently

## License

Based on STM32CubeWL example code. See original license in project files.

## Author

Modified from STM32CubeWL SubGHz_Phy_PingPong_DualCore example for REYAX LoRa transmission with ADC sensor reading.

## Version History

- **v1.0**: Initial simplified version
  - Removed PingPong master/slave logic
  - Added ADC reading and calibration
  - Implemented REYAX frame format
  - Periodic transmission every 2 seconds
