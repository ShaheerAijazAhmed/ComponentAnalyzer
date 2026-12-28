// SelfTest.h - hold the button while powering on, with the terminals EMPTY.
#pragma once

void printResistorCheck();   // Serial: estimated value of each "470k" resistor
bool runSelfTest();  // checks wiring and leakage, then stores stray capacitance
