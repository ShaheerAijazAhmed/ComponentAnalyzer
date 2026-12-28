#include "Hardware.h"

static Drive current[3] = {FLOAT_PIN, FLOAT_PIN, FLOAT_PIN};

static void release(uint8_t pin) {
  pinMode(pin, INPUT);
  digitalWrite(pin, LOW);                   // pull-up off
}

static void output(uint8_t pin, uint8_t level) {
  digitalWrite(pin, level);
  pinMode(pin, OUTPUT);
}

void setTerminal(uint8_t t, Drive drive) {
  release(LOW_PIN[t]);
  release(HIGH_PIN[t]);
  release(SENSE_PIN[t]);

  // Safety interlock: never tie one terminal straight to 5 V and another to GND.
  for (uint8_t other = 0; other < 3; other++) {
    if (other == t) continue;
    if ((drive == GND_DIRECT && current[other] == VCC_DIRECT) ||
        (drive == VCC_DIRECT && current[other] == GND_DIRECT)) {
      drive = FLOAT_PIN;
    }
  }
  current[t] = drive;

  switch (drive) {
    case LOW_680:    output(LOW_PIN[t], LOW);    break;
    case HIGH_680:   output(LOW_PIN[t], HIGH);   break;
    case LOW_470K:   output(HIGH_PIN[t], LOW);   break;
    case HIGH_470K:  output(HIGH_PIN[t], HIGH);  break;
    case GND_DIRECT: output(SENSE_PIN[t], LOW);  break;
    case VCC_DIRECT: output(SENSE_PIN[t], HIGH); break;
    default: break;
  }
}

void resetTestingPins() {
  for (uint8_t t = 0; t < 3; t++) setTerminal(t, FLOAT_PIN);
}

float readCounts(uint8_t t, uint8_t samples) {
  // Throw away the first conversions so the sample capacitor can settle even
  // when the source resistance is 470k.
  for (uint8_t i = 0; i < 4; i++) analogRead(SENSE_PIN[t]);
  uint32_t sum = 0;
  for (uint8_t i = 0; i < samples; i++) sum += analogRead(SENSE_PIN[t]);
  return (float)sum / samples;
}

float highResistorCheck(uint8_t t) {
  resetTestingPins();
  output(LOW_PIN[t], HIGH);
  output(HIGH_PIN[t], LOW);
  delay(5);
  const float counts = readCounts(t, 64);
  resetTestingPins();
  return counts;
}

bool dischargeAll() {
  // Step 1: bleed through 680 ohm (safe current, about 7 mA).
  for (uint8_t t = 0; t < 3; t++) setTerminal(t, LOW_680);
  unsigned long start = millis();
  bool empty = false;
  while (!empty && millis() - start < 25000UL) {
    empty = true;
    for (uint8_t t = 0; t < 3; t++) {
      if (readCounts(t, 4) > 60.0f) empty = false;     // 0.3 V
    }
  }
  // Step 2: below 0.3 V a pin can short it directly (under 15 mA).
  if (empty) {
    for (uint8_t t = 0; t < 3; t++) setTerminal(t, GND_DIRECT);
    empty = false;
    while (!empty && millis() - start < 30000UL) {
      delay(2);
      empty = true;
      for (uint8_t t = 0; t < 3; t++) {
        if (readCounts(t, 4) > 1.0f) empty = false;
      }
    }
  }
  resetTestingPins();
  return empty;
}

float bandgapRatio() {
  ADCSRA = _BV(ADEN) | _BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0);
  ADMUX = _BV(REFS0) | 0x0E;                // AVcc reference, 1.1 V bandgap input
  delay(3);
  uint32_t sum = 0;
  for (uint8_t i = 0; i < 36; i++) {
    ADCSRA |= _BV(ADSC);
    while (ADCSRA & _BV(ADSC)) {}
    uint16_t value = ADC;
    if (i >= 4) sum += value;
  }
  return (float)sum / 32.0f / 1024.0f;
}

uint32_t timeCharge(uint8_t t, bool use470k) {
  // The drive pin starts LOW, then is switched HIGH with the timer running.
  const uint8_t pin = use470k ? HIGH_PIN[t] : LOW_PIN[t];
  setTerminal(t, use470k ? LOW_470K : LOW_680);

  // Comparator: (+) = 1.1 V bandgap, (-) = terminal through the ADC multiplexer.
  // Its output drives the Timer1 input capture, so timing is done in hardware.
  const uint8_t savedAdcsra = ADCSRA;
  ADCSRA &= ~_BV(ADEN);
  ADMUX = _BV(REFS0) | (SENSE_PIN[t] - A0);
  ADCSRB |= _BV(ACME);
  ACSR = _BV(ACBG) | _BV(ACIC);
  delayMicroseconds(200);                   // bandgap start-up

  TCCR1A = 0;
  TCCR1B = 0;
  TCNT1 = 0;
  TIFR1 = _BV(ICF1) | _BV(TOV1);            // clear flags (write 1)

  uint16_t overflows = 0;
  uint32_t ticks = CHARGE_TIMEOUT;

  volatile uint8_t *port = portOutputRegister(digitalPinToPort(pin));
  const uint8_t mask = digitalPinToBitMask(pin);

  noInterrupts();
  TCCR1B = _BV(CS10);                       // 16 MHz, capture on falling edge
  *port |= mask;                            // start charging
  interrupts();
  current[t] = use470k ? HIGH_470K : HIGH_680;

  while (overflows < 490) {                 // about 2 seconds
    const uint8_t flags = TIFR1;
    if (flags & _BV(ICF1)) {
      const uint16_t captured = ICR1;
      // An overflow that happened just before the capture is not counted yet.
      if ((TIFR1 & _BV(TOV1)) && captured < 0x8000) overflows++;
      ticks = ((uint32_t)overflows << 16) | captured;
      break;
    }
    if (flags & _BV(TOV1)) {
      TIFR1 = _BV(TOV1);
      overflows++;
    }
  }

  TCCR1B = 0;
  ACSR = _BV(ACD);                          // comparator off
  ADCSRB &= ~_BV(ACME);
  ADCSRA = savedAdcsra | _BV(ADEN);
  setTerminal(t, FLOAT_PIN);
  return ticks;
}
