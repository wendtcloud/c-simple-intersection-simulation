#ifndef SIMULATION_H
#define SIMULATION_H

#include "types.h"

// Queue operations
void queueInit(Queue& q);
int queuePush(Queue& q, const Vehicle& vehicle);
int queuePop(Queue& q, Vehicle& vehicle);
const Vehicle* queuePeekAt(const Queue& q, int indexFromFront);

// Traffic light operations
void lightsInit(TrafficLights& lights);
void lightsStep(TrafficLights& lights);
int inletHasGreen(const TrafficLights& lights, int inlet);
char lightLetter(const TrafficLights& lights, int inlet);
const char* lightName(const TrafficLights& lights, int inlet);

// Simulation state transitions
void simulationInit(Simulation& sim);
void clearCrossing(Simulation& sim);
int inletQueueLength(const Simulation& sim, int inlet);
int chooseLane(const Simulation& sim, int inlet);
void spawnVehicles(Simulation& sim, const ScenarioEvent events[], int eventCount);
void updateMaxQueues(Simulation& sim);
void serveVehicles(Simulation& sim);
void finishSimulationStep(Simulation& sim);

#endif