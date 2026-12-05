#ifndef SIMULATION_H
#define SIMULATION_H

#include "types.h"

void configInit(SimConfig& config);
int configIsValid(const SimConfig& config);

void queueInit(Queue& q);
int queuePush(Queue& q, Vehicle vehicle);
int queuePop(Queue& q, Vehicle& vehicle);
int queueInsertAt(Queue& q, int index, Vehicle vehicle);

void lightsInit(TrafficLights& lights, const SimConfig& config);
void lightsStep(TrafficLights& lights, const SimConfig& config);
int inletHasGreen(const TrafficLights& lights, int inlet);
char lightLetter(const TrafficLights& lights, int inlet);
const char* lightName(const TrafficLights& lights, int inlet);

void simulationInit(Simulation& sim, const SimConfig& config);
void clearCrossing(Simulation& sim);
int inletQueueLength(const Simulation& sim, int inlet);
int inletPriorityCount(const Simulation& sim, int inlet);
int chooseLane(const Simulation& sim, int inlet);
void spawnVehicles(Simulation& sim, const ScenarioEvent events[], int eventCount);
void applyPriorityRule(Simulation& sim);
void updateMaxQueues(Simulation& sim);
void serveVehicles(Simulation& sim);
void finishSimulationStep(Simulation& sim);

int generateRandomScenario(int seed, int steps, const int inletProb[INLET_COUNT],
                           int priorityProb, ScenarioEvent events[], int& eventCount);

#endif