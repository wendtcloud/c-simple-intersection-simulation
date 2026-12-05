#include <stdio.h>
#include "saveload.h"
#include "simulation.h"

static int failLoad(FILE* f, const char* msg) {
    printf("Error: %s\n", msg);
    fclose(f);
    return 0;
}

static int validInlet(int inlet) {
    return inlet >= 0 && inlet < INLET_COUNT;
}

static int validPriority(int priority) {
    return priority == VEHICLE_NORMAL || priority == VEHICLE_PRIORITY;
}

static int parseConfig(FILE* f, char line[], SimConfig& cfg) {
    if (!fgets(line, LINE_SIZE, f))
        return 0;
    if (sscanf(line, "CONFIG %d %d %d %d %d %d",
               &cfg.greenDuration, &cfg.yellowDuration,
               &cfg.lanes[0], &cfg.lanes[1], &cfg.lanes[2], &cfg.lanes[3]) != 6)
        return 0;
    return configIsValid(cfg);
}

static int parseSim(FILE* f, char line[], int& step, int& totalSteps, int& nextId) {
    if (!fgets(line, LINE_SIZE, f))
        return 0;
    if (sscanf(line, "SIM %d %d %d", &step, &totalSteps, &nextId) != 3)
        return 0;
    if (step < 0 || totalSteps < 1 || nextId < 1)
        return 0;
    if (totalSteps > MAX_SIMULATION_STEPS)
        return 0;
    return step <= totalSteps;
}

static int parseLights(FILE* f, char line[], const SimConfig& cfg,
                       int& phase, int& color, int& remaining) {
    if (!fgets(line, LINE_SIZE, f))
        return 0;
    if (sscanf(line, "LIGHTS %d %d %d", &phase, &color, &remaining) != 3)
        return 0;
    if (phase != PHASE_NS && phase != PHASE_EW)
        return 0;
    if (color != GREEN && color != YELLOW)
        return 0;
    if (remaining < 1)
        return 0;
    if (color == GREEN)
        return remaining <= cfg.greenDuration;
    return remaining <= cfg.yellowDuration;
}

static int statsAreValid(const Statistics& s) {
    if (s.arrived < 0 || s.served < 0 || s.rejected < 0)
        return 0;
    if (s.totalWaitSteps < 0 || s.priorityServed < 0)
        return 0;
    for (int i = 0; i < INLET_COUNT; i++) {
        if (s.maxQueue[i] < 0 || s.servedByInlet[i] < 0)
            return 0;
    }
    return 1;
}

static int parseStats(FILE* f, char line[], Simulation& sim) {
    if (!fgets(line, LINE_SIZE, f))
        return 0;
    if (sscanf(line, "STATS %d %d %d %d %d",
               &sim.stats.arrived, &sim.stats.served, &sim.stats.rejected,
               &sim.stats.totalWaitSteps, &sim.stats.priorityServed) != 5)
        return 0;

    if (!fgets(line, LINE_SIZE, f))
        return 0;
    if (sscanf(line, "MAXQ %d %d %d %d",
               &sim.stats.maxQueue[0], &sim.stats.maxQueue[1],
               &sim.stats.maxQueue[2], &sim.stats.maxQueue[3]) != 4)
        return 0;

    if (!fgets(line, LINE_SIZE, f))
        return 0;
    if (sscanf(line, "SERVED %d %d %d %d",
               &sim.stats.servedByInlet[0], &sim.stats.servedByInlet[1],
               &sim.stats.servedByInlet[2], &sim.stats.servedByInlet[3]) != 4)
        return 0;

    return statsAreValid(sim.stats);
}

static int parseOneVehicle(FILE* f, char line[], int expectedInlet, Vehicle& v) {
    if (!fgets(line, LINE_SIZE, f))
        return 0;
    if (sscanf(line, "VEH %d %d %d %d", &v.id, &v.inlet, &v.spawnStep, &v.priority) != 4)
        return 0;
    if (v.id < 1 || v.spawnStep < 0)
        return 0;
    if (!validPriority(v.priority))
        return 0;
    if (!validInlet(v.inlet))
        return 0;
    return v.inlet == expectedInlet;
}

static int parseOneQueue(FILE* f, char line[], Simulation& sim, int inlet, int lane) {
    int qInlet = -1;
    int qLane = -1;
    int qCount = 0;

    if (!fgets(line, LINE_SIZE, f))
        return 0;
    if (sscanf(line, "QUEUE %d %d %d", &qInlet, &qLane, &qCount) != 3)
        return 0;
    if (qInlet != inlet || qLane != lane)
        return 0;
    if (qCount < 0 || qCount > MAX_QUEUE_SIZE)
        return 0;

    for (int i = 0; i < qCount; i++) {
        Vehicle v;
        if (!parseOneVehicle(f, line, inlet, v))
            return 0;
        queuePush(sim.queues[inlet][lane], v);
    }
    return 1;
}

static int parseQueues(FILE* f, char line[], Simulation& sim) {
    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        for (int lane = 0; lane < sim.config.lanes[inlet]; lane++) {
            if (!parseOneQueue(f, line, sim, inlet, lane))
                return 0;
        }
    }
    return 1;
}

static int parseEvents(FILE* f, char line[], ScenarioEvent events[], int& eventCount) {
    ScenarioEvent loaded[MAX_EVENTS];
    int count = 0;

    if (!fgets(line, LINE_SIZE, f))
        return 0;
    if (sscanf(line, "EVENTS %d", &count) != 1)
        return 0;
    if (count < 0 || count > MAX_EVENTS)
        return 0;

    for (int i = 0; i < count; i++) {
        if (!fgets(line, LINE_SIZE, f))
            return 0;
        if (sscanf(line, "EV %d %d %d", &loaded[i].step, &loaded[i].inlet, &loaded[i].priority) != 3)
            return 0;
        if (loaded[i].step < 0 || loaded[i].step > MAX_SCENARIO_STEP)
            return 0;
        if (!validInlet(loaded[i].inlet) || !validPriority(loaded[i].priority))
            return 0;
    }

    for (int i = 0; i < count; i++)
        events[i] = loaded[i];
    eventCount = count;
    return 1;
}

int saveSimulationState(const char fileName[], const Simulation& sim,
                        const ScenarioEvent events[], int eventCount) {
    FILE* f = fopen(fileName, "w");
    if (!f) {
        printf("Error: cannot open '%s' for writing.\n", fileName);
        return 0;
    }

    fprintf(f, "CONFIG %d %d %d %d %d %d\n",
            sim.config.greenDuration, sim.config.yellowDuration,
            sim.config.lanes[0], sim.config.lanes[1],
            sim.config.lanes[2], sim.config.lanes[3]);
    fprintf(f, "SIM %d %d %d\n", sim.step, sim.totalSteps, sim.nextId);
    fprintf(f, "LIGHTS %d %d %d\n",
            sim.lights.phase, sim.lights.color, sim.lights.remaining);
    fprintf(f, "STATS %d %d %d %d %d\n",
            sim.stats.arrived, sim.stats.served, sim.stats.rejected,
            sim.stats.totalWaitSteps, sim.stats.priorityServed);
    fprintf(f, "MAXQ %d %d %d %d\n",
            sim.stats.maxQueue[0], sim.stats.maxQueue[1],
            sim.stats.maxQueue[2], sim.stats.maxQueue[3]);
    fprintf(f, "SERVED %d %d %d %d\n",
            sim.stats.servedByInlet[0], sim.stats.servedByInlet[1],
            sim.stats.servedByInlet[2], sim.stats.servedByInlet[3]);

    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        for (int lane = 0; lane < sim.config.lanes[inlet]; lane++) {
            const Queue& q = sim.queues[inlet][lane];
            fprintf(f, "QUEUE %d %d %d\n", inlet, lane, q.count);
            for (int i = 0; i < q.count; i++) {
                fprintf(f, "VEH %d %d %d %d\n",
                        q.items[i].id, q.items[i].inlet,
                        q.items[i].spawnStep, q.items[i].priority);
            }
        }
    }

    fprintf(f, "EVENTS %d\n", eventCount);
    for (int i = 0; i < eventCount; i++)
        fprintf(f, "EV %d %d %d\n", events[i].step, events[i].inlet, events[i].priority);

    int err = ferror(f);
    fclose(f);
    if (err) {
        printf("Error: failed while writing '%s'.\n", fileName);
        return 0;
    }
    return 1;
}

int loadSimulationState(const char fileName[], Simulation& sim,
                        ScenarioEvent events[], int& eventCount) {
    FILE* f = fopen(fileName, "r");
    if (!f) {
        printf("Error: cannot open '%s' for reading.\n", fileName);
        return 0;
    }

    char line[LINE_SIZE];
    SimConfig cfg;
    int step = 0;
    int totalSteps = 0;
    int nextId = 0;
    int phase = 0;
    int color = 0;
    int remaining = 0;

    if (!parseConfig(f, line, cfg))
        return failLoad(f, "invalid CONFIG line.");

    if (!parseSim(f, line, step, totalSteps, nextId))
        return failLoad(f, "invalid SIM line.");

    if (!parseLights(f, line, cfg, phase, color, remaining))
        return failLoad(f, "invalid LIGHTS line.");

    simulationInit(sim, cfg);
    sim.step = step;
    sim.totalSteps = totalSteps;
    sim.nextId = nextId;
    sim.lights.phase = phase;
    sim.lights.color = color;
    sim.lights.remaining = remaining;

    if (!parseStats(f, line, sim))
        return failLoad(f, "invalid stats lines.");

    if (!parseQueues(f, line, sim))
        return failLoad(f, "invalid queue data.");

    if (!parseEvents(f, line, events, eventCount))
        return failLoad(f, "invalid event data.");

    fclose(f);
    return 1;
}