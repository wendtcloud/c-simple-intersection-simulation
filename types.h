#ifndef TYPES_H
#define TYPES_H

#define INLET_COUNT 4               // inlets: N, E, S, W
#define MAX_LANES 3                 // lanes per inlet
#define DEFAULT_LANES 1             // initial lanes per inlet
#define DEFAULT_GREEN_DURATION 15   // simulation steps
#define DEFAULT_YELLOW_DURATION 3   // simulation steps
#define MAX_SIGNAL_DURATION 100     // simulation steps
#define MAX_QUEUE_SIZE  100          // vehicles per lane
#define MAX_EVENTS 1000             // scenario events
#define MAX_SCENARIO_STEP 10000     // simulation steps
#define MAX_SIMULATION_STEPS 10000  // simulation steps
#define LINE_SIZE 128               // chars per file line
#define FILE_NAME_SIZE 256          // chars in file name
#define QUEUE_SLOTS 3               // vehicles drawn per lane
#define ANIM_FRAMES 4               // crossing animation frames
#define STEP_DELAY_MS 220           // ms per waiting frame
#define ANIM_FRAME_MS 120           // ms per crossing frame
#define GRID_ROWS 27
#define GRID_COLS 85

#define INLET_N 0
#define INLET_E 1
#define INLET_S 2
#define INLET_W 3
const char INLET_LETTERS[] = "NESW";

#define PHASE_NS 0
#define PHASE_EW 1

#define GREEN 0
#define YELLOW 1

#define MODE_AUTO 0
#define MODE_STEP 1

#define VEHICLE_NORMAL 0
#define VEHICLE_PRIORITY 1

struct Vehicle {
    int id;
    int inlet;
    int spawnStep;
    int priority;
};

struct Queue {
    Vehicle items[MAX_QUEUE_SIZE];
    int count;
};

struct SimConfig {
    int lanes[INLET_COUNT];
    int greenDuration;    // simulation steps
    int yellowDuration;   // simulation steps
};

struct TrafficLights {
    int phase;
    int color;
    int remaining;        // steps
};

struct ScenarioEvent {
    int step;
    int inlet;
    int priority;
};

struct Statistics {
    int arrived;
    int served;
    int rejected;
    int priorityServed;
    int totalWaitSteps;
    int maxQueue[INLET_COUNT];
    int servedByInlet[INLET_COUNT];
};

struct CrossingCar {
    int active;
    int id;
    int priority;
};

struct Simulation {
    SimConfig config;
    Queue queues[INLET_COUNT][MAX_LANES];
    TrafficLights lights;
    Statistics stats;
    CrossingCar crossing[INLET_COUNT][MAX_LANES];
    int nextId;
    int step;
    int totalSteps;
};

#endif