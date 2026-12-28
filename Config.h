// Config.h - wiring and calibration. Edit this file only for normal changes.
#pragma once
#include <Arduino.h>

// ---------------------------------------------------------------- wiring
const uint8_t BUTTON_PIN = 2;                       // button to GND

// Terminal index 0 = T1, 1 = T2, 2 = T3
const uint8_t LOW_PIN[3]   = {8, 10, 12};           // 680 ohm drive pins (D8..D13 only)
const uint8_t HIGH_PIN[3]  = {9, 11, 13};           // 470k drive pins   (any digital pin)
const uint8_t SENSE_PIN[3] = {A0, A1, A2};          // wired straight to the terminal

// ---------------------------------------------------------------- calibration
// Put the values your multimeter shows for each resistor here (ohms).
const float R_LOW[3]  = {680.0f, 680.0f, 680.0f};
// The weak-drive resistors on D9/D11/D13 (now 100k; change here if you fit another value).
const float R_HIGH[3] = {100000.0f, 100000.0f, 100000.0f};

// Output resistance of an ATmega328P pin (datasheet typical values).
const float PIN_R_HIGH = 25.0f;                     // pin driving 5 V
const float PIN_R_LOW  = 22.0f;                     // pin driving 0 V

// Breadboard + pin capacitance, used until the self-test has stored real values.
const float DEFAULT_STRAY_PF = 35.0f;
const float MIN_CAP_PF = 25.0f;                     // below this = nothing there

const unsigned long SCREEN_MS = 3000;              // time per result screen

// ---------------------------------------------------------------- thresholds
// ADC counts are 0..1023 of the 5 V supply (1 count = about 4.9 mV).
const float CONDUCT_COUNTS   = 7.0f;    // across 680 ohm: more than 50 uA flows
const float CHARGING_COUNTS  = 4.0f;    // current falling = capacitor charging
const float HIGH_R_COUNTS    = 20.0f;   // across the high resistor: below about 5 Mohm (100k)
const float SHORT_OHMS       = 2.0f;
const float HIGH_RANGE_OHMS  = 8200.0f;   // sqrt(680 * 100k): best range switch point
const float LED_MIN_VF       = 1.50f;   // silicon/Schottky stay below 1 V at 3 mA
const float MAX_JUNCTION_V   = 4.2f;    // no diode or LED drops more than this
const float MIN_HFE         = 10.0f;   // less than this is not a working BJT
