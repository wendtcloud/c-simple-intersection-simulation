#include <stdlib.h>
#include "simulation.h"

void configInit(SimConfig& config) {
    for (int i = 0; i < INLET_COUNT; i++)
        config.lanes[i] = DEFAULT_LANES;
    config.greenDuration = DEFAULT_GREEN_DURATION;
    config.yellowDuration = DEFAULT_YELLOW_DURATION;
}

int configIsValid(const SimConfig& config) {
    for (int i = 0; i < INLET_COUNT; i++) {
        if (config.lanes[i] < 1 || config.lanes[i] > MAX_LANES)
            return 0;
    }
    if (config.greenDuration < 1 || config.greenDuration > MAX_SIGNAL_DURATION)
        return 0;
    if (config.yellowDuration < 1 || config.yellowDuration > MAX_SIGNAL_DURATION)
        return 0;
    return 1;
}

void queueInit(Queue& q) {
    q.count = 0;
}

int queuePush(Queue& q, Vehicle vehicle) {
    if (q.count >= MAX_QUEUE_SIZE)
        return 0;
    q.items[q.count++] = vehicle;
    return 1;
}

int queuePop(Queue& q, Vehicle& vehicle) {
    if (q.count <= 0)
        return 0;
    vehicle = q.items[0];
    for (int i = 1; i < q.count; i++)
        q.items[i - 1] = q.items[i];
    q.count--;
    return 1;
}

int queueInsertAt(Queue& q, int index, Vehicle vehicle) {
    if (q.count >= MAX_QUEUE_SIZE || index < 0 || index > q.count)
        return 0;
    for (int i = q.count; i > index; i--)
        q.items[i] = q.items[i - 1];
    q.items[index] = vehicle;
    q.count++;
    return 1;
}

void lightsInit(TrafficLights& lights, const SimConfig& config) {
    lights.phase = PHASE_NS;
    lights.color = GREEN;
    lights.remaining = config.greenDuration;
}

void lightsStep(TrafficLights& lights, const SimConfig& config) {
    lights.remaining--;
    if (lights.remaining > 0)
        return;

    if (lights.color == GREEN) {
        lights.color = YELLOW;
        lights.remaining = config.yellowDuration;
    } else {
        lights.phase = 1 - lights.phase;
        lights.color = GREEN;
        lights.remaining = config.greenDuration;
    }
}

int inletHasGreen(const TrafficLights& lights, int inlet) {
    return inlet % 2 == lights.phase && lights.color == GREEN;
}

char lightLetter(const TrafficLights& lights, int inlet) {
    if (inlet % 2 != lights.phase)
        return 'R';
    return lights.color == GREEN ? 'G' : 'Y';
}

const char* lightName(const TrafficLights& lights, int inlet) {
    if (inlet % 2 != lights.phase)
        return "RED";
    return lights.color == GREEN ? "GREEN" : "YELLOW";
}

void clearCrossing(Simulation& sim) {
    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        for (int lane = 0; lane < MAX_LANES; lane++) {
            sim.crossing[inlet][lane].active = 0;
            sim.crossing[inlet][lane].id = 0;
            sim.crossing[inlet][lane].priority = VEHICLE_NORMAL;
        }
    }
}

void simulationInit(Simulation& sim, const SimConfig& config) {
    sim.config = config;

    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        sim.stats.maxQueue[inlet] = 0;
        sim.stats.servedByInlet[inlet] = 0;
        for (int lane = 0; lane < MAX_LANES; lane++)
            queueInit(sim.queues[inlet][lane]);
    }

    lightsInit(sim.lights, sim.config);
    clearCrossing(sim);

    sim.stats.arrived = 0;
    sim.stats.served = 0;
    sim.stats.rejected = 0;
    sim.stats.priorityServed = 0;
    sim.stats.totalWaitSteps = 0;
    sim.nextId = 1;
    sim.step = 0;
    sim.totalSteps = 0;
}

int inletQueueLength(const Simulation& sim, int inlet) {
    int total = 0;
    for (int lane = 0; lane < sim.config.lanes[inlet]; lane++)
        total += sim.queues[inlet][lane].count;
    return total;
}

int inletPriorityCount(const Simulation& sim, int inlet) {
    int total = 0;
    for (int lane = 0; lane < sim.config.lanes[inlet]; lane++) {
        for (int i = 0; i < sim.queues[inlet][lane].count; i++) {
            if (sim.queues[inlet][lane].items[i].priority == VEHICLE_PRIORITY)
                total++;
        }
    }
    return total;
}

static int phaseHasPriority(const Simulation& sim, int phase) {
    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        if (inlet % 2 == phase && inletPriorityCount(sim, inlet) > 0)
            return 1;
    }
    return 0;
}

int chooseLane(const Simulation& sim, int inlet) {
    int best = 0;
    for (int lane = 1; lane < sim.config.lanes[inlet]; lane++) {
        if (sim.queues[inlet][lane].count < sim.queues[inlet][best].count)
            best = lane;
    }
    return best;
}

void spawnVehicles(Simulation& sim, const ScenarioEvent events[], int eventCount) {
    for (int i = 0; i < eventCount; i++) {
        if (events[i].step != sim.step)
            continue;

        Vehicle v;
        v.id = sim.nextId++;
        v.inlet = events[i].inlet;
        v.spawnStep = sim.step;
        v.priority = events[i].priority;
        sim.stats.arrived++;

        int lane = chooseLane(sim, v.inlet);
        Queue& q = sim.queues[v.inlet][lane];
        int added = 0;

        if (v.priority == VEHICLE_PRIORITY) {
            int pos = 0;
            while (pos < q.count && q.items[pos].priority == VEHICLE_PRIORITY)
                pos++;
            added = queueInsertAt(q, pos, v);
        } else {
            added = queuePush(q, v);
        }

        if (!added)
            sim.stats.rejected++;
    }
}

void applyPriorityRule(Simulation& sim) {
    if (sim.lights.color != GREEN)
        return;
    if (phaseHasPriority(sim, sim.lights.phase))
        return;
    if (phaseHasPriority(sim, 1 - sim.lights.phase)) {
        sim.lights.color = YELLOW;
        sim.lights.remaining = sim.config.yellowDuration;
    }
}

void updateMaxQueues(Simulation& sim) {
    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        int len = inletQueueLength(sim, inlet);
        if (len > sim.stats.maxQueue[inlet])
            sim.stats.maxQueue[inlet] = len;
    }
}

void serveVehicles(Simulation& sim) {
    clearCrossing(sim);

    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        int green = inletHasGreen(sim.lights, inlet);
        int yellow = (inlet % 2 == sim.lights.phase && sim.lights.color == YELLOW);
        if (!green && !yellow)
            continue;

        for (int lane = 0; lane < sim.config.lanes[inlet]; lane++) {
            Queue& q = sim.queues[inlet][lane];
            if (q.count == 0)
                continue;
            if (!green && q.items[0].priority != VEHICLE_PRIORITY)
                continue;

            Vehicle v;
            queuePop(q, v);

            sim.stats.served++;
            sim.stats.servedByInlet[inlet]++;
            if (v.priority == VEHICLE_PRIORITY)
                sim.stats.priorityServed++;
            sim.stats.totalWaitSteps += sim.step - v.spawnStep;

            sim.crossing[inlet][lane].active = 1;
            sim.crossing[inlet][lane].id = v.id;
            sim.crossing[inlet][lane].priority = v.priority;
        }
    }
}

void finishSimulationStep(Simulation& sim) {
    clearCrossing(sim);

    int holdGreen = (sim.lights.color == GREEN && phaseHasPriority(sim, sim.lights.phase));
    if (!holdGreen)
        lightsStep(sim.lights, sim.config);

    sim.step++;
}

int generateRandomScenario(int seed, int steps, const int inletProb[INLET_COUNT], int priorityProb, ScenarioEvent events[], int& eventCount) {
    eventCount = 0;
    srand((unsigned int)seed);

    for (int step = 0; step < steps; step++) {
        for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
            if (rand() % 100 >= inletProb[inlet])
                continue;

            if (eventCount >= MAX_EVENTS)
                return 1;

            events[eventCount].step = step;
            events[eventCount].inlet = inlet;
            events[eventCount].priority = VEHICLE_NORMAL;
            if (priorityProb > 0 && rand() % 100 < priorityProb)
                events[eventCount].priority = VEHICLE_PRIORITY;
            eventCount++;
        }
    }
    return 0;
}