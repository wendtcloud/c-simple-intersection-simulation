#ifndef SAVELOAD_H
#define SAVELOAD_H

#include "types.h"

int saveSimulationState(const char fileName[], const Simulation& sim,
                        const ScenarioEvent events[], int eventCount);
int loadSimulationState(const char fileName[], Simulation& sim,
                        ScenarioEvent events[], int& eventCount);

#endif