// Display.h - 16x2 I2C LCD output (also mirrored to the Serial Monitor).
#pragma once
#include "Analyzer.h"

void initializeLCD();
void showText(const char *line1, const char *line2);
uint8_t resultScreens(const Result &r);
void displayResults(const Result &r, uint8_t screen);
