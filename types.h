#ifndef TYPES_H
#define TYPES_H

// ---------- Settings (units are in the comments) ----------
#define INLET_COUNT 4               // number of roads (N, E, S, W)
#define MAX_LANES 3                 // max lanes on one road (the drawing has room for 3)
#define DEFAULT_LANES 1             // lanes on every road at the start
#define DEFAULT_GREEN_DURATION 15   // simulation steps
#define DEFAULT_YELLOW_DURATION 3   // simulation steps
#define MAX_SIGNAL_DURATION 100     // simulation steps (limit for green and yellow)
#define MAX_QUEUE_SIZE 100          // vehicles in one lane
#define MAX_EVENTS 1000             // vehicles in one scenario
#define MAX_SCENARIO_STEP 10000     // simulation steps
#define MAX_SIMULATION_STEPS 10000  // simulation steps
#define LINE_SIZE 128               // characters in one line read from a file or keyboard
#define FILE_NAME_SIZE 256          // characters in a file name
#define QUEUE_SLOTS 3               // waiting cars drawn per lane
#define ANIM_FRAMES 4               // frames of a car crossing
#define STEP_DELAY_MS 220           // milliseconds of waiting before a step
#define ANIM_FRAME_MS 120           // milliseconds per crossing frame
#define GRID_ROWS 27                // rows of the ASCII picture
#define GRID_COLS 85                // columns of the ASCII picture

// Roads (the order is the same as the letters in INLET_LETTERS)
#define INLET_N 0
#define INLET_E 1
#define INLET_S 2
#define INLET_W 3
const char INLET_LETTERS[] = "NESW";

// Phases: N and S roads go together, E and W roads go together
#define PHASE_NS 0
#define PHASE_EW 1

// Light colors
#define GREEN 0
#define YELLOW 1

// Run modes
#define MODE_AUTO 0
#define MODE_STEP 1

// Vehicle types
#define VEHICLE_NORMAL 0
#define VEHICLE_PRIORITY 1

// ---------- Data structures ----------
struct Vehicle {
    int id;
    int inlet;
    int spawnStep;   // step in which the vehicle appeared
    int priority;    // VEHICLE_NORMAL or VEHICLE_PRIORITY
};

struct Queue {
    Vehicle items[MAX_QUEUE_SIZE];   // items[0] is the front of the queue
    int count;
};

struct SimConfig {
    int lanes[INLET_COUNT];   // lanes on each road
    int greenDuration;        // simulation steps
    int yellowDuration;       // simulation steps
};

struct TrafficLights {
    int phase;       // PHASE_NS or PHASE_EW
    int color;       // GREEN or YELLOW
    int remaining;   // steps left before the color changes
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
    int active;     // 1 if a car crosses in this lane now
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