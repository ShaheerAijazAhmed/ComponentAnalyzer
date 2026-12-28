#include "Analyzer.h"
#include "Hardware.h"
#include <EEPROM.h>
#include <math.h>

static float strayPF[3] = {DEFAULT_STRAY_PF, DEFAULT_STRAY_PF, DEFAULT_STRAY_PF};
static const uint16_t EEPROM_MAGIC = 0xCA11;

void loadCalibration() {
  uint16_t magic;
  EEPROM.get(0, magic);
  if (magic == EEPROM_MAGIC) EEPROM.get(2, strayPF);
}

void saveStray(const float values[3]) {
  for (uint8_t i = 0; i < 3; i++) strayPF[i] = values[i];
  EEPROM.put(2, strayPF);
  EEPROM.put(0, EEPROM_MAGIC);
}

// ------------------------------------------------------------------ probes

struct Probe {
  bool  conducts;     // DC current through the 680 ohm path
  bool  charging;     // current was falling: capacitor
  float volts;        // voltage across the part
  float ohms;         // resistance if it is a resistor
};

static bool discharged = true;

static void prepare() {
  if (!dischargeAll()) discharged = false;
}

static float resistance(float va, float vb, float refOhms) {
  // Same current through the part and the lower resistor:
  // Rx = (Va - Vb) / (Vb / Rref)
  float drop = va - vb;
  if (drop < 0) drop = 0;
  return drop * refOhms / vb;
}

// a -> 680 -> 5 V, b -> 680 -> GND, third terminal floating.
static Probe probe680(uint8_t a, uint8_t b) {
  Probe p = {false, false, 0, 0};
  prepare();
  setTerminal(b, LOW_680);
  setTerminal(a, HIGH_680);
  delay(1);
  const float early = readCounts(b, 8);
  delay(25);
  float vb = readCounts(b, 64);
  float va = readCounts(a, 64);
  p.charging = (early - vb) > CHARGING_COUNTS;

  // A very big capacitor changes so slowly that it first looks like a short.
  if (!p.charging && vb > CONDUCT_COUNTS && (va - vb) < 12.0f) {
    delay(400);
    const float later = readCounts(b, 64);
    p.charging = (vb - later) > 2.0f;
    vb = later;
    va = readCounts(a, 64);
  }

  p.conducts = vb > CONDUCT_COUNTS;

  // The Nano's on-board LED on D13 leaks the T3 470k to ground, so a "floating"
  // T3 can bias a PNP base on. A real path still conducts with T3 pulled up.
  if (p.conducts && !p.charging && a != 2 && b != 2) {
    setTerminal(2, HIGH_470K);
    delay(5);
    p.conducts = readCounts(b, 32) > CONDUCT_COUNTS;
    setTerminal(2, FLOAT_PIN);
  }
  p.volts = (va - vb) * 5.0f / 1024.0f;
  if (p.conducts) p.ohms = resistance(va, vb, R_LOW[b] + PIN_R_LOW);

  Serial.print(F("  680  T")); Serial.print(a + 1); Serial.print(F(">T")); Serial.print(b + 1);
  Serial.print(F(" early=")); Serial.print(early);
  Serial.print(F(" va=")); Serial.print(va);
  Serial.print(F(" vb=")); Serial.println(vb);
  resetTestingPins();
  return p;
}

// a -> 680 -> 5 V, b -> 470k -> GND. Finds large resistors.
static Probe probe470k(uint8_t a, uint8_t b) {
  Probe p = {false, false, 0, 0};
  prepare();
  setTerminal(b, LOW_470K);
  setTerminal(a, HIGH_680);

  float previous = 2000.0f, vb = 0;
  uint8_t steady = 0;
  for (uint8_t i = 0; i < 60 && steady < 2; i++) {
    delay(10);
    vb = readCounts(b, 32);
    if (fabs(previous - vb) <= 1.5f) steady++; else steady = 0;
    previous = vb;
  }
  const float va = readCounts(a, 32);
  p.charging = (steady < 2);
  p.conducts = vb > HIGH_R_COUNTS;
  p.volts = (va - vb) * 5.0f / 1024.0f;
  if (p.conducts) p.ohms = resistance(va, vb, R_HIGH[b] + PIN_R_LOW);

  Serial.print(F("  470k T")); Serial.print(a + 1); Serial.print(F(">T")); Serial.print(b + 1);
  Serial.print(F(" va=")); Serial.print(va);
  Serial.print(F(" vb=")); Serial.println(vb);
  resetTestingPins();
  return p;
}

// ------------------------------------------------------------------ capacitor

float rawCapacitancePF(uint8_t plus, uint8_t minus) {
  const float ratio = bandgapRatio();              // threshold / supply

  prepare();
  setTerminal(minus, GND_DIRECT);
  uint32_t ticks = timeCharge(plus, false);
  float ohms = R_LOW[plus] + PIN_R_HIGH;

  // Small capacitor: 680 ohm is too fast, use 470k for 700x more resolution.
  if (ticks != CHARGE_TIMEOUT && ticks < 3200UL) {
    prepare();
    setTerminal(minus, GND_DIRECT);
    ticks = timeCharge(plus, true);
    ohms = R_HIGH[plus] + PIN_R_HIGH;
  }
  resetTestingPins();

  Serial.print(F("  cap  T")); Serial.print(plus + 1); Serial.print(F(">T")); Serial.print(minus + 1);
  Serial.print(F(" ticks=")); Serial.print(ticks);
  Serial.print(F(" R=")); Serial.print(ohms);
  Serial.print(F(" ratio=")); Serial.println(ratio, 4);

  if (ticks == CHARGE_TIMEOUT) return -1.0f;

  // The "ground" end of the capacitor sits on a pin with a little resistance, so
  // the terminal starts slightly above 0 V. t = Rtotal * C * k
  const float total = ohms + PIN_R_LOW;
  const float k = log((ohms / total) / (1.0f - ratio));
  return (ticks / 16.0e6f) / (total * k) * 1.0e12f;
}

static Result capacitorResult(uint8_t a, uint8_t b) {
  Result r = {};
  const float pf = rawCapacitancePF(a, b);
  prepare();
  if (pf < 0) { r.type = PART_UNKNOWN; return r; }  // too large or leaky
  const float net = pf - strayPF[a];
  // Unstable readings can look like "charging" but have no real capacitance.
  if (net < MIN_CAP_PF) { r.type = PART_UNKNOWN; return r; }
  r.type = PART_CAPACITOR;
  r.a = a; r.b = b;
  r.value = net * 1.0e-12f;
  return r;
}

// ------------------------------------------------------------------ transistor

struct Gain { float hfe; bool saturated; float vbe; };

static Gain measureHFE(uint8_t base, uint8_t col, uint8_t emi, bool npn) {
  prepare();
  setTerminal(emi,  npn ? GND_DIRECT : VCC_DIRECT);
  setTerminal(col,  npn ? HIGH_680   : LOW_680);
  setTerminal(base, npn ? HIGH_470K  : LOW_470K);
  delay(10);
  const float vc = readCounts(col, 64);
  const float vb = readCounts(base, 64);
  const float ve = readCounts(emi, 64);
  resetTestingPins();

  Gain g = {0, false, 0};
  float dropC, dropB, vce, vbe, pinR;
  if (npn) { dropC = 1023.5f - vc; dropB = 1023.5f - vb; vce = vc - ve; vbe = vb - ve; pinR = PIN_R_HIGH; }
  else     { dropC = vc;           dropB = vb;           vce = ve - vc; vbe = ve - vb; pinR = PIN_R_LOW; }

  g.vbe = vbe * 5.0f / 1024.0f;
  g.saturated = vce * 5.0f / 1024.0f < 0.30f;
  if (dropC > 2.0f && dropB > 1.0f) {
    const float ic = dropC / (R_LOW[col] + pinR);
    const float ib = dropB / (R_HIGH[base] + pinR);
    g.hfe = ic / ib;
  }
  Serial.print(npn ? F("  NPN") : F("  PNP"));
  Serial.print(F(" B=T")); Serial.print(base + 1);
  Serial.print(F(" C=T")); Serial.print(col + 1);
  Serial.print(F(" E=T")); Serial.print(emi + 1);
  Serial.print(F(" hFE=")); Serial.println(g.hfe);
  return g;
}

// Both junctions share the base. The C/E choice is the one with the higher gain,
// because a transistor used backwards has very little gain.
static Result identifyBJT(uint8_t base, uint8_t x, uint8_t y, bool npn) {
  Result r = {};
  const Gain xy = measureHFE(base, x, y, npn);
  const Gain yx = measureHFE(base, y, x, npn);
  const bool first = xy.hfe >= yx.hfe;
  const Gain best = first ? xy : yx;

  if (best.hfe < MIN_HFE) { r.type = PART_UNKNOWN; return r; }
  r.type = npn ? PART_NPN : PART_PNP;
  r.a = base;
  r.b = first ? x : y;
  r.c = first ? y : x;
  r.hfe = best.hfe;
  r.hfeIsMinimum = best.saturated;
  r.vf = best.vbe;
  return r;
}

// ------------------------------------------------------------------ identify

static const uint8_t PAIR[3][2] = {{0, 1}, {0, 2}, {1, 2}};

static bool similar(float x, float y) {
  return fabs(x - y) <= 0.15f * (x > y ? x : y) + 3.0f;
}

// Remeasures with 470k when that range is more accurate.
static float bestOhms(uint8_t a, uint8_t b, float lowRangeOhms) {
  if (lowRangeOhms < HIGH_RANGE_OHMS) return lowRangeOhms;
  const Probe p = probe470k(a, b);
  return p.conducts ? p.ohms : lowRangeOhms;
}

static Result resistiveResult(const float ohms[3]) {
  Result r = {};
  uint8_t count = 0, last = 0;
  for (uint8_t i = 0; i < 3; i++) {
    r.net[i] = ohms[i];
    if (ohms[i] >= 0) { count++; last = i; }
  }
  if (count == 1) {
    r.a = PAIR[last][0];
    r.b = PAIR[last][1];
    r.value = ohms[last];
    r.type = r.value < SHORT_OHMS ? PART_SHORT : PART_RESISTOR;
  } else {
    r.type = PART_NETWORK;
  }
  return r;
}

static Result identify() {
  Result r = {};
  Probe link[3][3];

  // 1. DC conduction map in all six directions.
  for (uint8_t a = 0; a < 3; a++) {
    for (uint8_t b = 0; b < 3; b++) {
      if (a == b) continue;
      link[a][b] = probe680(a, b);
      if (link[a][b].charging) return capacitorResult(a, b);
      if (!discharged) return r;
    }
  }

  uint8_t forward = 0;                     // number of one-way (junction) paths
  uint8_t twoWay = 0, oneWayPairs = 0;
  uint8_t from[6], to[6];
  float ohms[3] = {-1, -1, -1};

  for (uint8_t i = 0; i < 3; i++) {
    const uint8_t a = PAIR[i][0], b = PAIR[i][1];
    bool ab = link[a][b].conducts, ba = link[b][a].conducts;
    // A resistor near 100k can pass the current threshold one way only (noise).
    // No junction drops this much, so leave it for the 470k range in step 5.
    if (ab != ba && (ab ? link[a][b] : link[b][a]).volts > MAX_JUNCTION_V) ab = ba = false;
    if (ab && ba && similar(link[a][b].ohms, link[b][a].ohms)) {
      ohms[i] = 0.5f * (link[a][b].ohms + link[b][a].ohms);
      twoWay++;
      continue;
    }
    if (ab) { from[forward] = a; to[forward] = b; forward++; }
    if (ba) { from[forward] = b; to[forward] = a; forward++; }
    if (ab != ba) oneWayPairs++;
    if (ab && ba) { r.type = PART_UNKNOWN; return r; }
  }

  // 2. Resistors.
  if (twoWay > 0 && forward == 0) {
    for (uint8_t i = 0; i < 3; i++) {
      if (ohms[i] >= 0) ohms[i] = bestOhms(PAIR[i][0], PAIR[i][1], ohms[i]);
    }
    return resistiveResult(ohms);
  }
  if (twoWay > 0) { r.type = PART_UNKNOWN; return r; }

  // 3. Single junction: diode or LED.
  if (forward == 1) {
    r.a = from[0]; r.b = to[0];
    r.vf = link[r.a][r.b].volts;
    r.type = r.vf >= LED_MIN_VF ? PART_LED : PART_DIODE;
    return r;
  }

  // 4. Two junctions with a common end: bipolar transistor.
  if (forward == 2 && oneWayPairs == 2) {
    if (from[0] == from[1]) return identifyBJT(from[0], to[0], to[1], true);
    if (to[0] == to[1])     return identifyBJT(to[0], from[0], from[1], false);
  }
  if (forward > 0) { r.type = PART_UNKNOWN; return r; }

  // 5. Nothing at 680 ohm: large resistor?
  bool found = false;
  for (uint8_t i = 0; i < 3; i++) {
    const uint8_t a = PAIR[i][0], b = PAIR[i][1];
    const Probe ab = probe470k(a, b);
    if (ab.charging) return capacitorResult(a, b);
    if (!ab.conducts) continue;
    const Probe ba = probe470k(b, a);
    if (!ba.conducts || !similar(ab.ohms, ba.ohms)) { r.type = PART_UNKNOWN; return r; }
    ohms[i] = 0.5f * (ab.ohms + ba.ohms);
    found = true;
  }
  if (found) return resistiveResult(ohms);

  // 6. No DC path anywhere: small capacitor, or nothing at all.
  float bestPF = 0;
  uint8_t bestPair = 0;
  for (uint8_t i = 0; i < 3; i++) {
    const float pf = rawCapacitancePF(PAIR[i][0], PAIR[i][1]) - strayPF[PAIR[i][0]];
    if (pf > bestPF) { bestPF = pf; bestPair = i; }
  }
  if (bestPF < MIN_CAP_PF) { r.type = PART_NONE; return r; }
  r.type = PART_CAPACITOR;
  r.a = PAIR[bestPair][0];
  r.b = PAIR[bestPair][1];
  r.value = bestPF * 1.0e-12f;
  return r;
}

Result analyzeComponent() {
  discharged = true;
  prepare();
  Result r = identify();
  prepare();                          // leave the part empty and the pins safe
  if (!discharged) { r = {}; r.type = PART_DISCHARGE_ERROR; }
  resetTestingPins();
  return r;
}
