# Smart Component Analyzer

Arduino Nano (ATmega328P) firmware that identifies electronic components placed on three test terminals and shows the result on an I2C LCD.

**Status:** tested in a simulator only.

## What it finds

| Component | Result shown |
|---|---|
| Resistor, capacitor | Type and value |
| Diode, LED | Type |
| NPN and PNP transistor | Pins and hFE |

## Hardware

- Arduino Nano (ATmega328P)
- I2C LCD (SDA = A4, SCL = A5)
- Three test terminals, each with a direct wire, a 680 Ω resistor and a 470 kΩ resistor
- One push button (D2 to GND)

## Getting started

1. Open `ComponentAnalyzer.ino` in the Arduino IDE, with all source files in a folder named `ComponentAnalyzer`.
2. Install the **LiquidCrystal I2C** library (by Frank de Brabander).
3. Select **Arduino Nano**, processor **ATmega328P (Old Bootloader)**, and upload.

Full wiring, self-test and troubleshooting steps are in [README_FIRST.txt](README_FIRST.txt).

## Safety

Discharge capacitors before testing, and never test powered circuits.
