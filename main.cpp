// Traffic intersection simulation - basic requirements (a-d)
// Build: g++ -Wall -Wextra -o intersection intersection.cpp

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <time.h>

// ===================================================================
// CONFIGURATION (units noted in comments)
// ===================================================================
#define INLET_COUNT 4
#define LANES_PER_INLET 3          // lanes per inlet (change if needed)
#define GREEN_DURATION 15          // steps
#define YELLOW_DURATION 3          // steps
#define MAX_QUEUE_SIZE 100         // vehicles per lane
#define MAX_EVENTS 1000            // scenario entries
#define MAX_SCENARIO_STEP 10000    // simulation steps
#define MAX_SIMULATION_STEPS 10000 // simulation steps
#define LINE_BUFFER_SIZE 128       // chars
#define FILE_NAME_SIZE 256         // chars
#define QUEUE_SLOTS 3              // queue depth slots shown per lane
#define ANIM_FRAMES 4              // frames for a car to cross and exit
#define STEP_DELAY_MS 220          // milliseconds per waiting step
#define ANIM_FRAME_MS 120          // milliseconds per crossing frame

#define GRID_ROWS 27
#define GRID_COLS 85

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

// ===================================================================
// INTERSECTION DISPLAY (GRID TOP-DOWN VIEW, RIGHT-HAND TRAFFIC)
// ===================================================================

void clearScreen() {
#ifdef _WIN32
    system("cls");
#else
    printf("\033[H\033[J");
#endif
}

void sleepMs(int milliseconds) {
    clock_t start = clock();

    while (((clock() - start) * 1000) / CLOCKS_PER_SEC < milliseconds) {
        // Wait for the next animation frame.
    }
}

void putText(char grid[GRID_ROWS][GRID_COLS], int row, int col, const char* text) {
    if (row < 0 || row >= GRID_ROWS) return;
    for (int i = 0; text[i] != '\0'; i++) {
        int c = col + i;
        if (c >= 0 && c < GRID_COLS - 1)
            grid[row][c] = text[i];
    }
}

void displayLaneQueue(const Queue& queue) {
    if (queue.count == 0) {
        printf("empty");
        return;
    }

    int shown = queue.count;
    if (shown > 10) shown = 10;

    for (int i = 0; i < shown; i++) {
        const Vehicle* v = queuePeekAt(queue, i);
        if (v != NULL) {
            printf("[%03d]", v->id);
            if (i < shown - 1) printf(" ");
        }
    }

    if (queue.count > shown)
        printf(" ... +%d more", queue.count - shown);
}

// Computes (row, col) for a crossing vehicle across the junction box
// (rows 8..20, cols 26..54) so it traverses and exits cleanly.
void crossingPos(int inlet, int lane, int frame, int& row, int& col) {
    int safeLane = lane % LANES_PER_INLET;

    if (inlet == INLET_N) {
        row = 8 + frame * 4;
        col = 28 + (safeLane % 3) * 4;
    } else if (inlet == INLET_S) {
        row = 20 - frame * 4;
        col = 42 + (safeLane % 3) * 4;
    } else if (inlet == INLET_E) {
        row = 9 + (safeLane % 3) * 2;
        col = 52 - frame * 10;
    } else {
        // INLET_W (3 lanes at rows 15, 17, 19)
        row = 15 + (safeLane % 3) * 2;
        col = 26 + frame * 10;
    }
}

// Places an individual signal indicator above/at each of the 3 lanes per inlet.
void drawPerLaneLights(char grid[GRID_ROWS][GRID_COLS], const TrafficLights& lights) {
    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        char tag[4] = {'[', lightLetter(lights, inlet), ']', '\0'};

        for (int lane = 0; lane < LANES_PER_INLET; lane++) {
            int r = 0;
            int c = 0;

            if (inlet == INLET_N) {
                r = 8;
                c = 28 + (lane % 3) * 4;
            } else if (inlet == INLET_S) {
                r = 20;
                c = 42 + (lane % 3) * 4;
            } else if (inlet == INLET_E) {
                r = 9 + (lane % 3) * 2;
                c = 51;
            } else {
                // INLET_W
                r = 15 + (lane % 3) * 2;
                c = 27;
            }

            putText(grid, r, c, tag);
        }
    }
}

// Draws a top-down right-hand traffic intersection with 3 separated lanes
// on every inlet, per-lane signal lights, and crossing vehicles.
void drawIntersection(const Simulation& sim, int animFrame) {
    char grid[GRID_ROWS][GRID_COLS];

    for (int r = 0; r < GRID_ROWS; r++) {
        for (int c = 0; c < GRID_COLS - 1; c++)
            grid[r][c] = ' ';
        grid[r][GRID_COLS - 1] = '\0';
    }

    // Vertical road boundaries (cols 26 and 54); junction box is rows 8..20
    for (int r = 1; r <= 7; r++) {
        grid[r][26] = '|';
        grid[r][54] = '|';
    }
    for (int r = 21; r <= 25; r++) {
        grid[r][26] = '|';
        grid[r][54] = '|';
    }

    // Lane dividers on North incoming (going down, cols 27..39) and South incoming (going up, cols 41..53)
    for (int r = 1; r <= 7; r++) {
        grid[r][31] = ':';
        grid[r][35] = ':';
        grid[r][40] = '|';
        grid[r][45] = ':';
        grid[r][49] = ':';
    }
    for (int r = 21; r <= 25; r++) {
        grid[r][31] = ':';
        grid[r][35] = ':';
        grid[r][40] = '|';
        grid[r][45] = ':';
        grid[r][49] = ':';
    }

    // Horizontal road boundaries (rows 8 and 20)
    for (int c = 8; c <= 25; c++) {
        grid[8][c] = '_';
        grid[20][c] = '_';
    }
    for (int c = 55; c <= 74; c++) {
        grid[8][c] = '_';
        grid[20][c] = '_';
    }

    // Horizontal lane separators:
    // East lanes at rows 9, 11, 13 | median at row 14 | West lanes at rows 15, 17, 19
    for (int c = 8; c <= 25; c++) {
        grid[10][c] = '-';
        grid[12][c] = '-';
        grid[14][c] = '=';
        grid[16][c] = '-';
        grid[18][c] = '-';
    }
    for (int c = 55; c <= 74; c++) {
        grid[10][c] = '-';
        grid[12][c] = '-';
        grid[14][c] = '=';
        grid[16][c] = '-';
        grid[18][c] = '-';
    }

    // Corner styling matching _| |_ and _   _
    grid[8][25] = '_';
    grid[8][26] = '|';
    grid[8][54] = '|';
    grid[8][55] = '_';
    putText(grid, 14, 38, "_   _");

    drawPerLaneLights(grid, sim.lights);

    char buf[20];

    // North approach queues (rows 7..5 going up, lanes at cols 28, 32, 36)
    for (int slot = 0; slot < QUEUE_SLOTS; slot++) {
        int r = 7 - slot;
        for (int lane = 0; lane < LANES_PER_INLET; lane++) {
            const Vehicle* v = queuePeekAt(sim.queues[INLET_N][lane], slot);
            if (v != NULL) {
                snprintf(buf, sizeof(buf), "%03d", v->id);
                putText(grid, r, 28 + (lane % 3) * 4, buf);
            }
        }
    }

    // South approach queues (rows 21..23 going down, strictly below row 20 border)
    for (int slot = 0; slot < QUEUE_SLOTS; slot++) {
        int r = 21 + slot;
        for (int lane = 0; lane < LANES_PER_INLET; lane++) {
            const Vehicle* v = queuePeekAt(sim.queues[INLET_S][lane], slot);
            if (v != NULL) {
                snprintf(buf, sizeof(buf), "%03d", v->id);
                putText(grid, r, 42 + (lane % 3) * 4, buf);
            }
        }
    }

    // East approach queues (top half of horizontal road, rows 9, 11, 13, going right-to-left)
    for (int lane = 0; lane < LANES_PER_INLET; lane++) {
        int r = 9 + (lane % 3) * 2;
        for (int slot = 0; slot < QUEUE_SLOTS; slot++) {
            const Vehicle* v = queuePeekAt(sim.queues[INLET_E][lane], slot);
            if (v != NULL) {
                snprintf(buf, sizeof(buf), "%03d", v->id);
                putText(grid, r, 56 + slot * 5, buf);
            }
        }
    }

    // West approach queues (bottom half of horizontal road, rows 15, 17, 19, going left-to-right)
    for (int lane = 0; lane < LANES_PER_INLET; lane++) {
        int r = 15 + (lane % 3) * 2;
        for (int slot = 0; slot < QUEUE_SLOTS; slot++) {
            const Vehicle* v = queuePeekAt(sim.queues[INLET_W][lane], slot);
            if (v != NULL) {
                snprintf(buf, sizeof(buf), "%03d", v->id);
                putText(grid, r, 21 - slot * 5, buf);
            }
        }
    }

    // Animate crossing vehicles moving through to the opposite side
    if (animFrame >= 0 && animFrame < ANIM_FRAMES) {
        for (int i = 0; i < INLET_COUNT; i++) {
            if (sim.crossing[i].active) {
                int r = 0, c = 0;
                crossingPos(i, sim.crossing[i].lane, animFrame, r, c);
                snprintf(buf, sizeof(buf), "%03d", sim.crossing[i].id);
                putText(grid, r, c, buf);
            }
        }
    }

    for (int r = 0; r < GRID_ROWS; r++)
        printf("%s\n", grid[r]);
}

void displayState(const Simulation& sim, int animFrame, const char* phaseNote) {
    printf("TRAFFIC INTERSECTION [%s]              STEP %d / %d\n",
           phaseNote, sim.step + 1, sim.totalSteps);
    printf("Phase: %-3s | Signal: %-6s | Next change in: %2d step(s) | Lanes: %d\n\n",
           sim.lights.phase == PHASE_NS ? "N-S" : "E-W",
           sim.lights.color == GREEN ? "GREEN" : "YELLOW",
           sim.lights.remaining,
           LANES_PER_INLET);

    drawIntersection(sim, animFrame);

    printf("\nCAR QUEUES (front of queue first)\n");
    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        printf("Inlet %c [%s | waiting: %d]:\n",
               INLET_LETTERS[inlet],
               lightName(sim.lights, inlet),
               inletQueueLength(sim, inlet));

        for (int lane = 0; lane < LANES_PER_INLET; lane++) {
            printf("  Lane %d [%c]: ", lane + 1, lightLetter(sim.lights, inlet));
            displayLaneQueue(sim.queues[inlet][lane]);
            printf("\n");
        }
    }

    printf("\nArrived: %d | Passed: %d | Rejected: %d\n",
           sim.stats.arrived, sim.stats.served, sim.stats.rejected);
    fflush(stdout);
}

// One step:
// 1. Spawn arrivals & display waiting queues
// 2. Pop cars on green & animate them all the way through to exit
void simulationStep(Simulation& sim,
                    const ScenarioEvent events[], int eventCount) {
    spawnVehicles(sim, events, eventCount);
    updateMaxQueues(sim);

    clearScreen();
    displayState(sim, -1, "WAITING");
    sleepMs(STEP_DELAY_MS);

    serveVehicles(sim);

    int anyCrossing = 0;
    for (int i = 0; i < INLET_COUNT; i++) {
        if (sim.crossing[i].active) anyCrossing = 1;
    }

    if (anyCrossing) {
        for (int f = 0; f < ANIM_FRAMES; f++) {
            clearScreen();
            displayState(sim, f, "CROSSING");
            sleepMs(ANIM_FRAME_MS);
        }
        clearCrossing(sim);
    }

    lightsStep(sim.lights);
    sim.step++;
}

void displaySummary(const Simulation& sim) {
    printf("\n===== SIMULATION SUMMARY (%d steps) =====\n", sim.step);
    printf("Vehicles that appeared: %d\n", sim.stats.arrived);
    printf("Vehicles served:        %d\n", sim.stats.served);
    printf("Vehicles rejected:      %d\n", sim.stats.rejected);

    printf("\nInlet | final queue | maximum queue\n");

    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        printf("  %c   | %11d | %13d\n",
               INLET_LETTERS[inlet],
               inletQueueLength(sim, inlet),
               sim.stats.maxQueue[inlet]);
    }
}

// ===================================================================
// SCENARIO FILE
// Format: one line = "step inlet", for example: 3 N
// Empty lines and lines beginning with # are ignored.
// ===================================================================

int inletFromLetter(char letter) {
    letter = (char)toupper((unsigned char)letter);

    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        if (INLET_LETTERS[inlet] == letter)
            return inlet;
    }

    return -1;
}

int loadScenario(const char fileName[],
                 ScenarioEvent events[], int& eventCount) {
    eventCount = 0;

    FILE* file = fopen(fileName, "r");

    if (file == NULL) {
        printf("Error: cannot open file '%s'\n", fileName);
        return 0;
    }

    char line[LINE_BUFFER_SIZE];
    int lineNumber = 0;
    int errors = 0;

    while (fgets(line, LINE_BUFFER_SIZE, file) != NULL) {
        lineNumber++;

        int length = (int)strlen(line);

        if (length == LINE_BUFFER_SIZE - 1 &&
            line[length - 1] != '\n') {
            printf("Error (line %d): line too long\n", lineNumber);
            errors++;

            int character;
            while ((character = fgetc(file)) != '\n' &&
                   character != EOF) {
            }
            continue;
        }

        int position = 0;

        while (line[position] == ' ' || line[position] == '\t')
            position++;

        if (line[position] == '\0' || line[position] == '\n' ||
            line[position] == '\r' || line[position] == '#') {
            continue;
        }

        int step;
        char letter;
        char extra;

        int fields = sscanf(line + position, "%d %c %c",
                            &step, &letter, &extra);

        if (fields < 2) {
            printf("Error (line %d): expected format 'step inlet'\n",
                   lineNumber);
            errors++;
            continue;
        }

        if (fields > 2) {
            printf("Error (line %d): extra data after inlet\n", lineNumber);
            errors++;
            continue;
        }

        if (step < 0 || step > MAX_SCENARIO_STEP) {
            printf("Error (line %d): step must be between 0 and %d\n",
                   lineNumber, MAX_SCENARIO_STEP);
            errors++;
            continue;
        }

        int inlet = inletFromLetter(letter);

        if (inlet < 0) {
            printf("Error (line %d): unknown inlet '%c'\n",
                   lineNumber, letter);
            errors++;
            continue;
        }

        if (eventCount >= MAX_EVENTS) {
            printf("Error: scenario limit of %d vehicles exceeded\n",
                   MAX_EVENTS);
            errors++;
            break;
        }

        events[eventCount].step = step;
        events[eventCount].inlet = inlet;
        eventCount++;
    }

    fclose(file);

    if (errors > 0) {
        printf("Scenario rejected: %d error(s).\n", errors);
        eventCount = 0;
        return 0;
    }

    if (eventCount == 0) {
        printf("Error: scenario contains no vehicles\n");
        return 0;
    }

    return 1;
}

// ===================================================================
// TEXT USER INTERFACE
// ===================================================================

int readNumber(const char prompt[], int minimum, int maximum) {
    char buffer[LINE_BUFFER_SIZE];

    while (1) {
        printf("%s", prompt);

        if (fgets(buffer, LINE_BUFFER_SIZE, stdin) == NULL)
            return -1;

        int value;
        char extra;

        if (sscanf(buffer, "%d %c", &value, &extra) != 1) {
            printf("Error: enter an integer.\n");
            continue;
        }

        if (value < minimum || value > maximum) {
            printf("Error: enter a value from %d to %d.\n",
                   minimum, maximum);
            continue;
        }

        return value;
    }
}

int readFileName(char fileName[]) {
    printf("Enter scenario file name: ");

    if (fgets(fileName, FILE_NAME_SIZE, stdin) == NULL)
        return 0;

    int length = (int)strlen(fileName);

    while (length > 0 &&
           (fileName[length - 1] == '\n' ||
            fileName[length - 1] == '\r')) {
        fileName[length - 1] = '\0';
        length--;
    }

    return length > 0;
}

void runSimulation(const ScenarioEvent events[], int eventCount) {
    int steps = readNumber("How many steps to simulate? ",
                           1, MAX_SIMULATION_STEPS);

    if (steps < 0) return;

    static Simulation sim;

    simulationInit(sim);
    sim.totalSteps = steps;

    for (int i = 0; i < steps; i++)
        simulationStep(sim, events, eventCount);

    clearScreen();
    displaySummary(sim);
}

int main() {
    static ScenarioEvent events[MAX_EVENTS];

    int eventCount = 0;
    int scenarioLoaded = 0;

    printf("=== Intersection simulation ===\n");
    printf("Inlets: 4 | Lanes per inlet: %d\n", LANES_PER_INLET);
    printf("Green: %d steps | Yellow: %d steps\n",
           GREEN_DURATION, YELLOW_DURATION);

    while (1) {
        printf("\n1. Load scenario from file\n");
        printf("2. Run simulation\n");
        printf("0. Exit\n");

        int choice = readNumber("Choice: ", 0, 2);

        if (choice <= 0) break;

        if (choice == 1) {
            char fileName[FILE_NAME_SIZE];

            if (!readFileName(fileName))
                continue;

            scenarioLoaded = loadScenario(fileName, events, eventCount);

            if (scenarioLoaded)
                printf("Loaded %d vehicles.\n", eventCount);
        } else {
            if (!scenarioLoaded) {
                printf("Load a valid scenario first (option 1).\n");
                continue;
            }

            runSimulation(events, eventCount);
        }
    }

    return 0;
}