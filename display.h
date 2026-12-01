#ifndef DISPLAY_H
#define DISPLAY_H

#include "types.h"

void clearScreen();
void sleepMs(int milliseconds);
void displayState(const Simulation& sim, int animFrame, const char* phaseNote);
void displaySummary(const Simulation& sim);

#endif