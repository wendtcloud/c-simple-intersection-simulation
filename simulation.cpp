#include <stddef.h>
#include "simulation.h"

// ===================================================================
// QUEUES
// ===================================================================

void queueInit(Queue& q) {
    q.head = 0;
    q.count = 0;
}

int queuePush(Queue& q, const Vehicle& vehicle) {
    if (q.count == MAX_QUEUE_SIZE) return 0;

    int position = (q.head + q.count) % MAX_QUEUE_SIZE;
    q.items[position] = vehicle;
    q.count++;
    return 1;
}

int queuePop(Queue& q, Vehicle& vehicle) {
    if (q.count == 0) return 0;

    vehicle = q.items[q.head];
    q.head = (q.head + 1) % MAX_QUEUE_SIZE;
    q.count--;
    return 1;
}

const Vehicle* queuePeekAt(const Queue& q, int indexFromFront) {
    if (indexFromFront < 0 || indexFromFront >= q.count) return NULL;
    int position = (q.head + indexFromFront) % MAX_QUEUE_SIZE;
    return &q.items[position];
}

// ===================================================================
// TRAFFIC LIGHTS
// ===================================================================

void lightsInit(TrafficLights& lights) {
    lights.phase = PHASE_NS;
    lights.color = GREEN;
    lights.remaining = GREEN_DURATION;
}

void lightsStep(TrafficLights& lights) {
    lights.remaining--;

    if (lights.remaining > 0) return;

    if (lights.color == GREEN) {
        lights.color = YELLOW;
        lights.remaining = YELLOW_DURATION;
    } else {
        lights.phase = 1 - lights.phase;
        lights.color = GREEN;
        lights.remaining = GREEN_DURATION;
    }
}

int inletHasGreen(const TrafficLights& lights, int inlet) {
    return inlet % 2 == lights.phase && lights.color == GREEN;
}

char lightLetter(const TrafficLights& lights, int inlet) {
    if (inlet % 2 != lights.phase) return 'R';
    return lights.color == GREEN ? 'G' : 'Y';
}

const char* lightName(const TrafficLights& lights, int inlet) {
    if (inlet % 2 != lights.phase) return "RED";
    return lights.color == GREEN ? "GREEN" : "YELLOW";
}

// ===================================================================
// SIMULATION
// ===================================================================

void clearCrossing(Simulation& sim) {
    for (int i = 0; i < INLET_COUNT; i++) {
        sim.crossing[i].active = 0;
        sim.crossing[i].id = 0;
        sim.crossing[i].inlet = i;
        sim.crossing[i].lane = 0;
    }
}

void simulationInit(Simulation& sim) {
    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        sim.stats.maxQueue[inlet] = 0;

        for (int lane = 0; lane < LANES_PER_INLET; lane++)
            queueInit(sim.queues[inlet][lane]);
    }

    lightsInit(sim.lights);
    clearCrossing(sim);

    sim.stats.arrived = 0;
    sim.stats.served = 0;
    sim.stats.rejected = 0;
    sim.nextId = 1;
    sim.step = 0;
    sim.totalSteps = 0;
}

int inletQueueLength(const Simulation& sim, int inlet) {
    int total = 0;

    for (int lane = 0; lane < LANES_PER_INLET; lane++)
        total += sim.queues[inlet][lane].count;

    return total;
}

int chooseLane(const Simulation& sim, int inlet) {
    int shortestLane = 0;

    for (int lane = 1; lane < LANES_PER_INLET; lane++) {
        if (sim.queues[inlet][lane].count <
            sim.queues[inlet][shortestLane].count) {
            shortestLane = lane;
        }
    }

    return shortestLane;
}

void spawnVehicles(Simulation& sim,
                   const ScenarioEvent events[], int eventCount) {
    for (int i = 0; i < eventCount; i++) {
        if (events[i].step != sim.step) continue;

        Vehicle vehicle;
        vehicle.id = sim.nextId;
        vehicle.inlet = events[i].inlet;
        vehicle.spawnStep = sim.step;
        vehicle.priority = 0;
        sim.nextId++;

        sim.stats.arrived++;

        int lane = chooseLane(sim, vehicle.inlet);

        if (!queuePush(sim.queues[vehicle.inlet][lane], vehicle))
            sim.stats.rejected++;
    }
}

void updateMaxQueues(Simulation& sim) {
    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        int length = inletQueueLength(sim, inlet);

        if (length > sim.stats.maxQueue[inlet])
            sim.stats.maxQueue[inlet] = length;
    }
}

// During each green step, one vehicle leaves each active inlet.
// The longest lane is served first so that vehicles leave in an orderly way.
void serveVehicles(Simulation& sim) {
    clearCrossing(sim);

    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        if (!inletHasGreen(sim.lights, inlet)) continue;

        int laneToServe = -1;
        int longestQueue = 0;

        for (int lane = 0; lane < LANES_PER_INLET; lane++) {
            int length = sim.queues[inlet][lane].count;
            if (length > longestQueue) {
                longestQueue = length;
                laneToServe = lane;
            }
        }

        if (laneToServe >= 0) {
            Vehicle vehicle;
            if (queuePop(sim.queues[inlet][laneToServe], vehicle)) {
                sim.stats.served++;
                sim.crossing[inlet].active = 1;
                sim.crossing[inlet].id = vehicle.id;
                sim.crossing[inlet].inlet = inlet;
                sim.crossing[inlet].lane = laneToServe;
            }
        }
    }
}

void finishSimulationStep(Simulation& sim) {
    clearCrossing(sim);
    lightsStep(sim.lights);
    sim.step++;
}