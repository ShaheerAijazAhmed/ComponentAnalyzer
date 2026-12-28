// Analyzer.h - measurement and identification algorithms.
#pragma once
#include "Config.h"

enum PartType : uint8_t {
  PART_NONE, PART_SHORT, PART_RESISTOR, PART_NETWORK, PART_CAPACITOR,
  PART_DIODE, PART_LED, PART_NPN, PART_PNP, PART_UNKNOWN, PART_DISCHARGE_ERROR
};

struct Result {
  PartType type;
  uint8_t a, b, c;      // two-pin parts: a-b (diode a = anode). BJT: B, C, E
  float value;          // ohms or farads
  float vf;             // diode/LED forward voltage, or BJT Vbe
  float hfe;
  bool  hfeIsMinimum;   // transistor saturated, real gain is higher
  float net[3];         // network: T1-T2, T1-T3, T2-T3 ohms (0 = open)
};

void  loadCalibration();
void  saveStray(const float strayPF[3]);
float rawCapacitancePF(uint8_t plus, uint8_t minus);   // before stray removal

// Runs the whole automatic test. Takes a fraction of a second to a few seconds.
Result analyzeComponent();
