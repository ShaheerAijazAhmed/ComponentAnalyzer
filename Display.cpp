#include "Display.h"
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

static LiquidCrystal_I2C lcd27(0x27, 16, 2);
static LiquidCrystal_I2C lcd3F(0x3F, 16, 2);
static LiquidCrystal_I2C *lcd = &lcd27;

// Character codes in the HD44780 font.
#define OHM   "\xF4"
#define MICRO "\xE4"

void initializeLCD() {
  Wire.begin();
  Wire.beginTransmission(0x27);
  if (Wire.endTransmission() != 0) lcd = &lcd3F;
  lcd->init();
  lcd->backlight();
}

static void printLine(uint8_t row, const char *text) {
  lcd->setCursor(0, row);
  uint8_t n = 0;
  while (n < 16 && text[n]) { lcd->print(text[n]); n++; }
  while (n < 16) { lcd->print(' '); n++; }
}

void showText(const char *line1, const char *line2) {
  printLine(0, line1);
  printLine(1, line2);
  Serial.print(F("[LCD] ")); Serial.print(line1);
  Serial.print(F(" | ")); Serial.println(line2);
}

// "4.68k" style: three significant digits.
static void number(char *out, float v) {
  const uint8_t decimals = v < 10 ? 2 : (v < 100 ? 1 : 0);
  dtostrf(v, 1, decimals, out);
}

static void formatOhms(char *out, float ohms) {
  const char *unit = OHM;
  if (ohms >= 999500.0f)   { ohms /= 1.0e6f; unit = "M" OHM; }
  else if (ohms >= 999.5f) { ohms /= 1.0e3f; unit = "k" OHM; }
  number(out, ohms);
  strcat(out, unit);
}

static void formatFarads(char *out, float f) {
  const char *unit = "pF";
  float v = f * 1.0e12f;
  if (v >= 999500.0f)   { v = f * 1.0e6f; unit = MICRO "F"; }
  else if (v >= 999.5f) { v = f * 1.0e9f; unit = "nF"; }
  number(out, v);
  strcat(out, unit);
}

uint8_t resultScreens(const Result &r) {
  switch (r.type) {
    case PART_DIODE:
    case PART_LED:
    case PART_NPN:
    case PART_PNP:     return 2;
    case PART_NETWORK: return 3;
    default:           return 1;
  }
}

void displayResults(const Result &r, uint8_t screen) {
  char l1[24] = "", l2[24] = "", num[16];

  switch (r.type) {
    case PART_NONE:
      strcpy(l1, "OPEN CIRCUIT");
      strcpy(l2, "NO COMPONENT");
      break;

    case PART_SHORT:
      strcpy(l1, "SHORT CIRCUIT");
      snprintf(l2, sizeof l2, "T%d - T%d", r.a + 1, r.b + 1);
      break;

    case PART_RESISTOR:
      snprintf(l1, sizeof l1, "RESISTOR T%d-T%d", r.a + 1, r.b + 1);
      formatOhms(num, r.value);
      snprintf(l2, sizeof l2, "Value: %s", num);
      break;

    case PART_NETWORK: {
      static const char *const names[3] = {"T1-T2", "T1-T3", "T2-T3"};
      strcpy(l1, "3-PIN RESISTOR");
      if (r.net[screen] < 0) strcpy(num, "OPEN");
      else formatOhms(num, r.net[screen]);
      snprintf(l2, sizeof l2, "%s: %s", names[screen], num);
      break;
    }

    case PART_CAPACITOR:
      snprintf(l1, sizeof l1, "CAPACITOR T%d-T%d", r.a + 1, r.b + 1);
      formatFarads(num, r.value);
      snprintf(l2, sizeof l2, "Value: %s", num);
      break;

    case PART_DIODE:
    case PART_LED:
      strcpy(l1, r.type == PART_LED ? "LED DETECTED" : "DIODE DETECTED");
      if (screen == 0) {
        snprintf(l2, sizeof l2, "A:T%d  K:T%d", r.a + 1, r.b + 1);
      } else {
        dtostrf(r.vf, 1, 2, num);
        snprintf(l2, sizeof l2, "Vf: %sV", num);
      }
      break;

    case PART_NPN:
    case PART_PNP: {
      const char *kind = r.type == PART_NPN ? "NPN" : "PNP";
      dtostrf(r.hfe, 1, 0, num);
      if (screen == 0) {
        snprintf(l1, sizeof l1, "%s B:T%d C:T%d", kind, r.a + 1, r.b + 1);
        snprintf(l2, sizeof l2, "E:T%d hFE:%s%s", r.c + 1, r.hfeIsMinimum ? ">" : "", num);
      } else {
        snprintf(l1, sizeof l1, "%s TRANSISTOR", kind);
        dtostrf(r.vf, 1, 2, num);
        snprintf(l2, sizeof l2, "Vbe: %sV  OK", num);
      }
      break;
    }

    case PART_DISCHARGE_ERROR:
      strcpy(l1, "DISCHARGE FAIL");
      strcpy(l2, "REMOVE THE PART");
      break;

    default:
      strcpy(l1, "UNKNOWN");
      strcpy(l2, "COMPONENT");
      break;
  }
  showText(l1, l2);
}
