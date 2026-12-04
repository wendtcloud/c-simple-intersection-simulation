#ifndef DISPLAY_H
#define DISPLAY_H

#include "types.h"

void clearScreen();
void displayState(const Simulation& sim, int animFrame, const char* phaseNote, int mode);
void displaySummary(const Simulation& sim);

#endif