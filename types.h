#ifndef TYPES_H
#define TYPES_H

// ===================================================================
// CONFIGURATION (units noted in comments)
// ===================================================================
#define INLET_COUNT 4              // number of intersection approaches (N, E, S, W)
#define LANES_PER_INLET 3          // lanes per approach
#define GREEN_DURATION 15          // simulation steps
#define YELLOW_DURATION 3          // simulation steps
#define MAX_QUEUE_SIZE 100         // vehicles per lane queue
#define MAX_EVENTS 1000            // scenario entries
#define MAX_SCENARIO_STEP 10000    // simulation steps
#define MAX_SIMULATION_STEPS 10000 // simulation steps
#define LINE_BUFFER_SIZE 128       // characters
#define FILE_NAME_SIZE 256         // characters
#define QUEUE_SLOTS 3              // waiting car slots drawn per lane
#define ANIM_FRAMES 4              // frames for a vehicle to cross and exit
#define STEP_DELAY_MS 220          // milliseconds per waiting step
#define ANIM_FRAME_MS 120          // milliseconds per crossing frame

#define GRID_ROWS 27               // ASCII canvas rows
#define GRID_COLS 85               // ASCII canvas columns

#define INLET_N 0
#define INLET_E 1
#define INLET_S 2
#define INLET_W 3

const char INLET_LETTERS[INLET_COUNT + 1] = "NESW";

#define PHASE_NS 0
#define PHASE_EW 1

// ===================================================================
// DATA STRUCTURES
// ===================================================================

enum LightColor { GREEN, YELLOW };

struct Vehicle {
    int id;
    int inlet;
    int spawnStep;
    int priority;
};

struct Queue {
    Vehicle items[MAX_QUEUE_SIZE];
    int head;
    int count;
};

struct TrafficLights {
    int phase;
    LightColor color;
    int remaining;
};

struct ScenarioEvent {
    int step;
    int inlet;
};

struct Statistics {
    int arrived;
    int served;
    int rejected;
    int maxQueue[INLET_COUNT];
};

struct CrossingCar {
    int active;
    int id;
    int inlet;
    int lane;
};

struct Simulation {
    Queue queues[INLET_COUNT][LANES_PER_INLET];
    TrafficLights lights;
    Statistics stats;
    CrossingCar crossing[INLET_COUNT];
    int nextId;
    int step;
    int totalSteps;
};

#endif