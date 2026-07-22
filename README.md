# Oil Pressure & Temperature Monitor (Bosch 026154401F)

Arduino application for reading and displaying values from the **Bosch 026154401F** combined sender (oil pressure + oil temperature), featuring:

- OLED display (SH1107, 128x128, I2C) for real-time visualization
- SD card logging of data and alarm events
- PWM outputs to drive physical analog gauges (pressure and temperature)
- Simulation of the oil pressure warning light on the instrument cluster
- Alarm (buzzer/LED/relay) in case of excessive temperature

## Required hardware

| Component | Notes |
|---|---|
| Arduino (Uno/Nano/compatible) | |
| Bosch 026154401F sender | provides two analog signals: oil pressure and oil temperature |
| SH1107 128x128 OLED display | I2C interface, address `0x3C` |
| SD card reader module | SPI interface |
| Relay / digital output | to simulate the oil pressure warning light on the cluster |

## Wiring (pins used)

| Function | Pin |
|---|---|
| Pressure analog input | `A0` |
| Temperature analog input | `A1` |
| Pressure gauge PWM output | `D5` |
| Temperature gauge PWM output | `D6` |
| Oil pressure warning light relay (cluster) | `D7` |
| Alarm output | `D8` |
| SD Chip Select | `D10` |
| OLED display | I2C (SDA/SCL) |

## How it works

1. The Bosch sender outputs two analog voltages (0–5V), read on `A0` (pressure) and `A1` (temperature).
2. Voltage values are converted into **bar** and **°C** using linear interpolation tables based on the sensor's calibration curves.
3. The converted values are:
   - shown on the OLED display;
   - output as PWM to drive traditional analog gauges;
   - logged to the SD card every 5 seconds (`log.txt`).
4. If the temperature exceeds **125 °C**, the alarm triggers: the digital output is activated, a blinking message appears on the display, the event is logged to the SD card, and the oil pressure warning light relay blinks (opens/closes) every **1 second**, overriding its normal pressure-based behavior for as long as the alarm is active.
5. Outside of an alarm, if the pressure drops below **1.5 bar**, the oil pressure warning light on the instrument cluster is simulated as on (via relay).

## SD card logging

The `log.txt` file is automatically created on first boot with the header:

```
Tempo(ms),Pressione(bar),Temperatura(C)
```

Each subsequent line records the timestamp, detected pressure, and temperature, as well as alarm activation/clearing events.

## Required libraries

- `SD.h`
- `SPI.h`
- `Wire.h`
- `Adafruit_GFX.h`
- `Adafruit_SH110X.h`

## Calibration

The `voltageTable`/`pressureTable` and `voltageTempTable`/`tempTable` arrays contain the voltage-to-pressure and voltage-to-temperature calibration points specific to the Bosch 026154401F sender. If a different sender is used, these tables must be updated with the correct characteristic curve.

## Possible future improvements

- Automatic calibration on startup
- Alarm thresholds configurable from the display
- Sending data via serial/Bluetooth to an external app
