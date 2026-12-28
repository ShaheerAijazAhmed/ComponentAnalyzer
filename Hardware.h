// Hardware.h - the only code that touches pins, ADC, comparator and Timer1.
#pragma once
#include "Config.h"

enum Drive : uint8_t {
  FLOAT_PIN,      // all three pins of the terminal are high impedance
  LOW_680,        // to GND through 680
  HIGH_680,       // to 5 V through 680
  LOW_470K,       // to GND through 470k
  HIGH_470K,      // to 5 V through 470k
  GND_DIRECT,     // sense pin as output LOW  (other terminals must use resistors)
  VCC_DIRECT      // sense pin as output HIGH (other terminals must use resistors)
};

const uint32_t CHARGE_TIMEOUT = 0xFFFFFFFFUL;

void  setTerminal(uint8_t t, Drive drive);
void  resetTestingPins();
float readCounts(uint8_t t, uint8_t samples = 32);
// Drives the 680 pin HIGH and the 470k pin LOW on one terminal and returns the
// ADC counts. About 1022 if the "470k" really is 470k; around 500 if it is 680.
float highResistorCheck(uint8_t t);
bool  dischargeAll();                      // false if a terminal stays charged
float bandgapRatio();                       // 1.1 V reference / supply voltage

// Charges terminal t through 680 or 470k and returns the Timer1 ticks
// (62.5 ns each) until it crosses the 1.1 V reference.
uint32_t timeCharge(uint8_t t, bool use470k);
