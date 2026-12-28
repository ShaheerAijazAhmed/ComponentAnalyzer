#include "SelfTest.h"
#include "Analyzer.h"
#include "Hardware.h"
#include "Display.h"

// Each step must swing the node, so a missing resistor or sense wire shows up.
static bool wiringOk(uint8_t t) {
  const Drive steps[5] = {LOW_470K, HIGH_680, LOW_680, HIGH_470K, LOW_470K};
  const char *const names[5] = {"470k low", "680 high", "680 low", "470k high", "470k low"};
  bool ok = true;
  for (uint8_t i = 0; i < 5; i++) {
    setTerminal(t, steps[i]);
    delay(20);
    const float v = readCounts(t);
    const bool high = steps[i] == HIGH_680 || steps[i] == HIGH_470K;
    const bool good = high ? v > 990.0f : v < 25.0f;
    Serial.print(F("  T")); Serial.print(t + 1); Serial.print(' ');
    Serial.print(names[i]); Serial.print(F(" -> ")); Serial.print(v);
    Serial.println(good ? F("  ok") : F("  FAIL"));
    if (!good && i > 0) ok = false;          // step 0 only sets a known start
  }
  resetTestingPins();
  return ok;
}

// Drive one terminal high through 680 while the other two are held low through
// 470k. Any voltage on the others means a leak or short between columns.
static bool leakageOk(uint8_t t) {
  bool ok = true;
  for (uint8_t o = 0; o < 3; o++) if (o != t) setTerminal(o, LOW_470K);
  setTerminal(t, HIGH_680);
  delay(50);
  for (uint8_t o = 0; o < 3; o++) {
    if (o == t) continue;
    const float v = readCounts(o, 64);
    if (v > 15.0f) {
      ok = false;
      Serial.print(F("  LEAK T")); Serial.print(t + 1);
      Serial.print(F(" -> T")); Serial.print(o + 1);
      Serial.print(F(" counts=")); Serial.println(v);
    }
  }
  resetTestingPins();
  return ok;
}

// The 680 pin pulls the terminal up, the "470k" pin pulls it down. Counts near
// 1022 mean the pull-down is large (470k). Counts near 500 mean it is only 680.
static float highResistorOhms(float counts) {
  if (counts > 1020.0f) return 1.0e9f;
  return (R_LOW[0] + PIN_R_HIGH) * counts / (1024.0f - counts) - PIN_R_LOW;
}

void printResistorCheck() {
  for (uint8_t t = 0; t < 3; t++) {
    const float counts = highResistorCheck(t);
    Serial.print(F("  T")); Serial.print(t + 1);
    Serial.print(F(" 470k check counts=")); Serial.print(counts);
    Serial.print(F(" -> about "));
    Serial.print(highResistorOhms(counts), 0);
    Serial.println(F(" ohm"));
  }
}

bool runSelfTest() {
  char line[17];
  showText("SELF TEST", "Remove all parts");
  delay(3000);

  for (uint8_t t = 0; t < 3; t++) {
    const float counts = highResistorCheck(t);
    Serial.print(F("  470k check T")); Serial.print(t + 1);
    Serial.print(F(" counts=")); Serial.println(counts);
    if (counts < 1000.0f) {                    // 100k gives about 1016, 470k about 1022
      snprintf(line, sizeof line, "T%d HIGH-R LOW", t + 1);
      showText("SELF TEST FAIL", line);
      return false;
    }
  }

  for (uint8_t t = 0; t < 3; t++) {
    dischargeAll();
    if (!wiringOk(t)) {
      snprintf(line, sizeof line, "CHECK T%d WIRING", t + 1);
      showText("SELF TEST FAIL", line);
      return false;
    }
  }
  for (uint8_t t = 0; t < 3; t++) {
    dischargeAll();
    if (!leakageOk(t)) {
      snprintf(line, sizeof line, "LEAK AT T%d", t + 1);
      showText("SELF TEST FAIL", line);
      return false;
    }
  }

  float stray[3];
  for (uint8_t t = 0; t < 3; t++) {
    const uint8_t other = t == 2 ? 0 : t + 1;
    float sum = 0;
    for (uint8_t i = 0; i < 8; i++) sum += rawCapacitancePF(t, other);
    stray[t] = sum / 8;
    Serial.print(F("  stray T")); Serial.print(t + 1);
    Serial.print(F(" = ")); Serial.print(stray[t]); Serial.println(F(" pF"));
    if (stray[t] < 0 || stray[t] > 200.0f) {
      showText("SELF TEST FAIL", "STRAY TOO HIGH");
      return false;
    }
  }
  saveStray(stray);
  showText("SELF TEST PASS", "Calibration set");
  return true;
}
