#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "simulation.h"

// ---------- Configuration ----------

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

// ---------- Queues ----------
// A queue is an array. items[0] is the first vehicle.

void queueInit(Queue& q) {
    q.count = 0;
}

// Adds a vehicle at the end. Returns 0 if the queue is full.
int queuePush(Queue& q, Vehicle vehicle) {
    if (q.count == MAX_QUEUE_SIZE) return 0;
    q.items[q.count] = vehicle;
    q.count++;
    return 1;
}

// Takes the first vehicle and moves the others one place forward.
int queuePop(Queue& q, Vehicle& vehicle) {
    if (q.count == 0) return 0;
    vehicle = q.items[0];
    for (int i = 1; i < q.count; i++)
        q.items[i - 1] = q.items[i];
    q.count--;
    return 1;
}

// Puts a vehicle at the given place and moves the later ones back.
int queueInsertAt(Queue& q, int index, Vehicle vehicle) {
    if (q.count == MAX_QUEUE_SIZE) return 0;
    if (index < 0 || index > q.count) return 0;
    for (int i = q.count; i > index; i--)
        q.items[i] = q.items[i - 1];
    q.items[index] = vehicle;
    q.count++;
    return 1;
}

// ---------- Traffic lights ----------

void lightsInit(TrafficLights& lights, const SimConfig& config) {
    lights.phase = PHASE_NS;
    lights.color = GREEN;
    lights.remaining = config.greenDuration;
}

// One step: green -> yellow -> green for the other phase.
void lightsStep(TrafficLights& lights, const SimConfig& config) {
    lights.remaining--;
    if (lights.remaining > 0) return;

    if (lights.color == GREEN) {
        lights.color = YELLOW;
        lights.remaining = config.yellowDuration;
    } else {
        lights.phase = 1 - lights.phase;
        lights.color = GREEN;
        lights.remaining = config.greenDuration;
    }
}

// Roads N and S are 0 and 2, roads E and W are 1 and 3,
// so (inlet % 2) is the phase of the road.
int inletHasGreen(const TrafficLights& lights, int inlet) {
    return inlet % 2 == lights.phase && lights.color == GREEN;
}

char lightLetter(const TrafficLights& lights, int inlet) {
    if (inlet % 2 != lights.phase) return 'R';
    if (lights.color == GREEN) return 'G';
    return 'Y';
}

const char* lightName(const TrafficLights& lights, int inlet) {
    if (inlet % 2 != lights.phase) return "RED";
    if (lights.color == GREEN) return "GREEN";
    return "YELLOW";
}

// ---------- Simulation ----------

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

// Number of priority vehicles waiting on one road (all lanes).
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

// 1 if any road of this phase has a priority vehicle waiting.
static int phaseHasPriority(const Simulation& sim, int phase) {
    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        if (inlet % 2 == phase && inletPriorityCount(sim, inlet) > 0)
            return 1;
    }
    return 0;
}

// A new vehicle goes to the shortest lane of its road.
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
        if (events[i].step != sim.step) continue;

        Vehicle vehicle;
        vehicle.id = sim.nextId;
        vehicle.inlet = events[i].inlet;
        vehicle.spawnStep = sim.step;
        vehicle.priority = events[i].priority;
        sim.nextId++;
        sim.stats.arrived++;

        int lane = chooseLane(sim, vehicle.inlet);
        Queue& queue = sim.queues[vehicle.inlet][lane];
        int added;

        if (vehicle.priority == VEHICLE_PRIORITY) {
            // goes before normal vehicles, but after earlier priority vehicles
            int position = 0;
            while (position < queue.count &&
                   queue.items[position].priority == VEHICLE_PRIORITY)
                position++;
            added = queueInsertAt(queue, position, vehicle);
        } else {
            added = queuePush(queue, vehicle);
        }

        if (!added)
            sim.stats.rejected++;
    }
}

// Priority rule: if the green phase has no priority vehicle waiting but the
// other phase has, the green changes to yellow at once, so the other phase
// gets green sooner.
void applyPriorityRule(Simulation& sim) {
    if (sim.lights.color != GREEN) return;
    if (phaseHasPriority(sim, sim.lights.phase)) return;

    if (phaseHasPriority(sim, 1 - sim.lights.phase)) {
        sim.lights.color = YELLOW;
        sim.lights.remaining = sim.config.yellowDuration;
    }
}

void updateMaxQueues(Simulation& sim) {
    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        int length = inletQueueLength(sim, inlet);
        if (length > sim.stats.maxQueue[inlet])
            sim.stats.maxQueue[inlet] = length;
    }
}

// On green, the first vehicle of every lane of a green road crosses.
// On yellow, only a priority vehicle that is first in its lane may cross.
void serveVehicles(Simulation& sim) {
    clearCrossing(sim);

    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        int green = inletHasGreen(sim.lights, inlet);
        int yellow = (inlet % 2 == sim.lights.phase && sim.lights.color == YELLOW);
        if (!green && !yellow) continue;

        for (int lane = 0; lane < sim.config.lanes[inlet]; lane++) {
            Queue& queue = sim.queues[inlet][lane];

            if (queue.count == 0) continue;
            if (!green && queue.items[0].priority != VEHICLE_PRIORITY) continue;

            Vehicle vehicle;
            queuePop(queue, vehicle);

            sim.stats.served++;
            sim.stats.servedByInlet[inlet]++;
            if (vehicle.priority == VEHICLE_PRIORITY)
                sim.stats.priorityServed++;
            sim.stats.totalWaitSteps += sim.step - vehicle.spawnStep;

            sim.crossing[inlet][lane].active = 1;
            sim.crossing[inlet][lane].id = vehicle.id;
            sim.crossing[inlet][lane].priority = vehicle.priority;
        }
    }
}

void finishSimulationStep(Simulation& sim) {
    clearCrossing(sim);

    // The green does not end while a priority vehicle still waits on it.
    int holdGreen = (sim.lights.color == GREEN &&
                     phaseHasPriority(sim, sim.lights.phase));
    if (!holdGreen)
        lightsStep(sim.lights, sim.config);

    sim.step++;
}

// ---------- Random traffic ----------

int generateRandomScenario(int seed, int steps, const int inletProb[INLET_COUNT],
                           int priorityProb, ScenarioEvent events[], int& eventCount) {
    eventCount = 0;
    srand((unsigned int)seed);

    for (int step = 0; step < steps; step++) {
        for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
            if (rand() % 100 >= inletProb[inlet]) continue;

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

// ---------- Saving and loading ----------
// The file is plain text, one line per item:
//   INTERSECTION_STATE_V3
//   CONFIG green yellow lanesN lanesE lanesS lanesW
//   SIM step totalSteps nextId
//   LIGHTS phase color remaining
//   STATS arrived served rejected totalWait priorityServed
//   MAXQ n e s w
//   SERVED_INLET n e s w
//   QUEUE inlet lane count    (followed by count lines: VEH id inlet spawnStep priority)
//   EVENTS count              (followed by count lines: EV step inlet priority)

int saveSimulationState(const char fileName[], const Simulation& sim,
                        const ScenarioEvent events[], int eventCount) {
    FILE* file = fopen(fileName, "w");
    if (file == NULL) {
        printf("Error: cannot open '%s' for writing.\n", fileName);
        return 0;
    }

    fprintf(file, "INTERSECTION_STATE_V3\n");
    fprintf(file, "CONFIG %d %d %d %d %d %d\n",
            sim.config.greenDuration, sim.config.yellowDuration,
            sim.config.lanes[0], sim.config.lanes[1],
            sim.config.lanes[2], sim.config.lanes[3]);
    fprintf(file, "SIM %d %d %d\n", sim.step, sim.totalSteps, sim.nextId);
    fprintf(file, "LIGHTS %d %d %d\n",
            sim.lights.phase, sim.lights.color, sim.lights.remaining);
    fprintf(file, "STATS %d %d %d %d %d\n",
            sim.stats.arrived, sim.stats.served, sim.stats.rejected,
            sim.stats.totalWaitSteps, sim.stats.priorityServed);
    fprintf(file, "MAXQ %d %d %d %d\n",
            sim.stats.maxQueue[0], sim.stats.maxQueue[1],
            sim.stats.maxQueue[2], sim.stats.maxQueue[3]);
    fprintf(file, "SERVED_INLET %d %d %d %d\n",
            sim.stats.servedByInlet[0], sim.stats.servedByInlet[1],
            sim.stats.servedByInlet[2], sim.stats.servedByInlet[3]);

    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        for (int lane = 0; lane < sim.config.lanes[inlet]; lane++) {
            const Queue& queue = sim.queues[inlet][lane];
            fprintf(file, "QUEUE %d %d %d\n", inlet, lane, queue.count);
            for (int i = 0; i < queue.count; i++) {
                fprintf(file, "VEH %d %d %d %d\n",
                        queue.items[i].id, queue.items[i].inlet,
                        queue.items[i].spawnStep, queue.items[i].priority);
            }
        }
    }

    fprintf(file, "EVENTS %d\n", eventCount);
    for (int i = 0; i < eventCount; i++)
        fprintf(file, "EV %d %d %d\n", events[i].step, events[i].inlet, events[i].priority);

    int writeError = ferror(file);
    fclose(file);

    if (writeError) {
        printf("Error: writing to '%s' failed.\n", fileName);
        return 0;
    }
    return 1;
}

// Prints the error, closes the file and returns 0 (used by loadSimulationState).
static int loadFail(FILE* file, const char* message) {
    printf("Error: %s\n", message);
    fclose(file);
    return 0;
}

int loadSimulationState(const char fileName[], Simulation& sim,
                        ScenarioEvent events[], int& eventCount) {
    FILE* file = fopen(fileName, "r");
    if (file == NULL) {
        printf("Error: cannot open '%s' for reading.\n", fileName);
        return 0;
    }

    // Everything is read into temp first, so a bad file cannot damage 'sim'.
    Simulation temp;
    ScenarioEvent tempEvents[MAX_EVENTS];
    SimConfig config;
    char line[LINE_SIZE];
    int color;

    if (fgets(line, LINE_SIZE, file) == NULL ||
        strncmp(line, "INTERSECTION_STATE_V3", 21) != 0)
        return loadFail(file, "this is not a valid state file.");

    if (fgets(line, LINE_SIZE, file) == NULL ||
        sscanf(line, "CONFIG %d %d %d %d %d %d",
               &config.greenDuration, &config.yellowDuration,
               &config.lanes[0], &config.lanes[1],
               &config.lanes[2], &config.lanes[3]) != 6 ||
        !configIsValid(config))
        return loadFail(file, "bad CONFIG line.");

    simulationInit(temp, config);

    if (fgets(line, LINE_SIZE, file) == NULL ||
        sscanf(line, "SIM %d %d %d", &temp.step, &temp.totalSteps, &temp.nextId) != 3)
        return loadFail(file, "bad SIM line.");
    if (temp.step < 0 || temp.totalSteps < 1 || temp.step > temp.totalSteps ||
        temp.totalSteps > MAX_SIMULATION_STEPS || temp.nextId < 1)
        return loadFail(file, "SIM values are out of range.");

    if (fgets(line, LINE_SIZE, file) == NULL ||
        sscanf(line, "LIGHTS %d %d %d",
               &temp.lights.phase, &color, &temp.lights.remaining) != 3)
        return loadFail(file, "bad LIGHTS line.");
    if (temp.lights.phase != PHASE_NS && temp.lights.phase != PHASE_EW)
        return loadFail(file, "bad light phase.");
    if (color != GREEN && color != YELLOW)
        return loadFail(file, "bad light color.");
    if (temp.lights.remaining < 1 ||
        (color == GREEN && temp.lights.remaining > config.greenDuration) ||
        (color == YELLOW && temp.lights.remaining > config.yellowDuration))
        return loadFail(file, "bad light time.");
    temp.lights.color = color;

    if (fgets(line, LINE_SIZE, file) == NULL ||
        sscanf(line, "STATS %d %d %d %d %d",
               &temp.stats.arrived, &temp.stats.served, &temp.stats.rejected,
               &temp.stats.totalWaitSteps, &temp.stats.priorityServed) != 5)
        return loadFail(file, "bad STATS line.");
    if (temp.stats.arrived < 0 || temp.stats.served < 0 || temp.stats.rejected < 0 ||
        temp.stats.totalWaitSteps < 0 || temp.stats.priorityServed < 0)
        return loadFail(file, "negative number in STATS.");

    if (fgets(line, LINE_SIZE, file) == NULL ||
        sscanf(line, "MAXQ %d %d %d %d",
               &temp.stats.maxQueue[0], &temp.stats.maxQueue[1],
               &temp.stats.maxQueue[2], &temp.stats.maxQueue[3]) != 4)
        return loadFail(file, "bad MAXQ line.");

    if (fgets(line, LINE_SIZE, file) == NULL ||
        sscanf(line, "SERVED_INLET %d %d %d %d",
               &temp.stats.servedByInlet[0], &temp.stats.servedByInlet[1],
               &temp.stats.servedByInlet[2], &temp.stats.servedByInlet[3]) != 4)
        return loadFail(file, "bad SERVED_INLET line.");

    for (int i = 0; i < INLET_COUNT; i++) {
        if (temp.stats.maxQueue[i] < 0 || temp.stats.servedByInlet[i] < 0)
            return loadFail(file, "negative number in statistics.");
    }

    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        for (int lane = 0; lane < config.lanes[inlet]; lane++) {
            int fileInlet = -1, fileLane = -1, count = -1;

            if (fgets(line, LINE_SIZE, file) == NULL ||
                sscanf(line, "QUEUE %d %d %d", &fileInlet, &fileLane, &count) != 3 ||
                fileInlet != inlet || fileLane != lane ||
                count < 0 || count > MAX_QUEUE_SIZE)
                return loadFail(file, "bad QUEUE line.");

            for (int i = 0; i < count; i++) {
                Vehicle v;
                if (fgets(line, LINE_SIZE, file) == NULL ||
                    sscanf(line, "VEH %d %d %d %d",
                           &v.id, &v.inlet, &v.spawnStep, &v.priority) != 4)
                    return loadFail(file, "bad VEH line.");
                if (v.id < 1 || v.inlet != inlet || v.spawnStep < 0 ||
                    (v.priority != VEHICLE_NORMAL && v.priority != VEHICLE_PRIORITY))
                    return loadFail(file, "vehicle values are out of range.");
                queuePush(temp.queues[inlet][lane], v);
            }
        }
    }

    int count = -1;
    if (fgets(line, LINE_SIZE, file) == NULL ||
        sscanf(line, "EVENTS %d", &count) != 1 || count < 0 || count > MAX_EVENTS)
        return loadFail(file, "bad EVENTS line.");

    for (int i = 0; i < count; i++) {
        if (fgets(line, LINE_SIZE, file) == NULL ||
            sscanf(line, "EV %d %d %d", &tempEvents[i].step,
                   &tempEvents[i].inlet, &tempEvents[i].priority) != 3)
            return loadFail(file, "bad EV line.");
        if (tempEvents[i].step < 0 || tempEvents[i].step > MAX_SCENARIO_STEP ||
            tempEvents[i].inlet < 0 || tempEvents[i].inlet >= INLET_COUNT ||
            (tempEvents[i].priority != VEHICLE_NORMAL &&
             tempEvents[i].priority != VEHICLE_PRIORITY))
            return loadFail(file, "event values are out of range.");
    }

    fclose(file);

    // The whole file is correct, so now we can copy it.
    sim = temp;
    eventCount = count;
    for (int i = 0; i < count; i++)
        events[i] = tempEvents[i];
    return 1;
}