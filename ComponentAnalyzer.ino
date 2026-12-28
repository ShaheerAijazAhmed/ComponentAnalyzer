/*
 * Smart Electronic Component Analyzer - Arduino Nano (ATmega328P)
 * Detects: resistor, capacitor, diode, LED, NPN, PNP (with B/C/E and hFE).
 *
 * Wiring: T1/T2/T3 -> A0/A1/A2 directly, 680 ohm to D8/D10/D12,
 * 470k to D9/D11/D13, button D2-GND, I2C LCD on A4 (SDA) / A5 (SCL).
 *
 * Library: "LiquidCrystal I2C" (Frank de Brabander).
 * NEVER connect a powered circuit or a charged high-voltage capacitor to T1-T3.
 */
#include "Config.h"
#include "Hardware.h"
#include "Analyzer.h"
#include "Display.h"
#include "SelfTest.h"

enum State : uint8_t { INITIALIZATION, READY, TESTING, RESULTS };

static State state = INITIALIZATION;
static Result result;
static uint8_t screen = 0;
static unsigned long screenTime = 0;

// True once per press, after 30 ms of stable contact.
static bool buttonPressed() {
  static bool stable = false, last = false;
  static unsigned long changed = 0;
  const bool down = digitalRead(BUTTON_PIN) == LOW;
  if (down != last) { last = down; changed = millis(); }
  if (millis() - changed >= 30 && down != stable) {
    stable = down;
    return stable;
  }
  return false;
}

// Typing 't' in the Serial Monitor (9600) starts a test like the button does.
// Typing 'd' prints a check of the three 470k resistors.
static bool serialTrigger() {
  bool asked = false;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == 't') asked = true;
    if (c == 'd') printResistorCheck();
  }
  return asked;
}

static void initializeSystem() {
  resetTestingPins();
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  Serial.begin(9600);
  Serial.println("M.Ammar 25fa-007-ce");
  initializeLCD();
  loadCalibration();
  showText("SMART COMPONENT", "    ANALYZER");
  delay(1500);
  showText("Initializing...", "Please Wait");
  delay(800);
  // Warn on the LCD if a high-value resistor is really a low value (e.g. 470 ohm).
  for (uint8_t t = 0; t < 3; t++) {
    if (highResistorCheck(t) < 1000.0f) {
      showText("CHECK D9 D11 D13", "HIGH RESISTORS");
      delay(3000);
      break;
    }
  }
  if (digitalRead(BUTTON_PIN) == LOW) {
    runSelfTest();
    while (digitalRead(BUTTON_PIN) == LOW) {}
    delay(3000);
  }
}

static void showReady() {
  showText("INSERT COMPONENT", "PRESS BUTTON");
  state = READY;
}

void setup() {
  initializeSystem();
  showReady();
}

void loop() {
  switch (state) {
    case READY:
      if (buttonPressed() || serialTrigger()) state = TESTING;
      break;

    case TESTING: {
      showText("Testing...", "Please Wait");
      const unsigned long started = millis();
      result = analyzeComponent();
      Serial.print(F("[test ms] "));
      Serial.println(millis() - started);
      screen = 0;
      displayResults(result, screen);
      screenTime = millis();
      state = RESULTS;
      break;
    }

    case RESULTS:
      if (buttonPressed() || serialTrigger()) {
        state = TESTING;                     // press again to test the next part
      } else if (resultScreens(result) > 1 && millis() - screenTime >= SCREEN_MS) {
        screen = (screen + 1) % resultScreens(result);
        displayResults(result, screen);
        screenTime = millis();
      }
      break;

    default:
      showReady();
      break;
  }
}
