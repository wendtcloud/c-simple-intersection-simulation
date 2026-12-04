// Traffic intersection simulation.
// Build: g++ -Wall -Wextra -o intersection main.cpp simulation.cpp display.cpp terminal.cpp

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "types.h"
#include "simulation.h"
#include "display.h"
#include "terminal.h"

// What happened during a step (used to stop the simulation early)
#define OUT_CONTINUE 0     // go on (or the simulation ended normally)
#define OUT_EXIT 1         // user left without saving
#define OUT_EXIT_SAVED 2   // user saved and left

// ---------- Reading from the keyboard ----------

// Asks until the user types an integer from minimum to maximum.
// Returns -1 if the input ended.
static int readNumber(const char prompt[], int minimum, int maximum) {
    char buffer[LINE_SIZE];

    while (1) {
        printf("%s", prompt);
        if (fgets(buffer, LINE_SIZE, stdin) == NULL)
            return -1;

        int value;
        char extra;
        if (sscanf(buffer, "%d %c", &value, &extra) != 1) {
            printf("Error: enter an integer.\n");
            continue;
        }
        if (value < minimum || value > maximum) {
            printf("Error: enter a value from %d to %d.\n", minimum, maximum);
            continue;
        }
        return value;
    }
}

// Reads a file name. Returns 0 if nothing was typed.
static int readFileName(const char prompt[], char fileName[]) {
    printf("%s", prompt);
    if (fgets(fileName, FILE_NAME_SIZE, stdin) == NULL)
        return 0;

    int length = strlen(fileName);
    while (length > 0 && (fileName[length - 1] == '\n' || fileName[length - 1] == '\r')) {
        fileName[length - 1] = '\0';
        length--;
    }
    return length > 0;
}

// ---------- Scenario file ----------
// One line = "step inlet" or "step inlet P" (P = priority vehicle).
// Example: 7 E P
// Empty lines and lines starting with # are ignored.

static int inletFromLetter(char letter) {
    letter = toupper(letter);
    for (int i = 0; i < INLET_COUNT; i++) {
        if (INLET_LETTERS[i] == letter)
            return i;
    }
    return -1;
}

static int loadScenario(const char fileName[], ScenarioEvent events[], int& eventCount) {
    eventCount = 0;

    FILE* file = fopen(fileName, "r");
    if (file == NULL) {
        printf("Error: cannot open file '%s'\n", fileName);
        return 0;
    }

    char line[LINE_SIZE];
    int lineNumber = 0;
    int errors = 0;

    while (fgets(line, LINE_SIZE, file) != NULL) {
        lineNumber++;

        // skip spaces at the start of the line
        int pos = 0;
        while (line[pos] == ' ' || line[pos] == '\t')
            pos++;

        // skip empty lines and comments
        if (line[pos] == '\0' || line[pos] == '\n' || line[pos] == '\r' || line[pos] == '#')
            continue;

        int step;
        char inletText[LINE_SIZE];
        char flagText[LINE_SIZE];
        char extraText[LINE_SIZE];
        int fields = sscanf(line + pos, "%d %s %s %s", &step, inletText, flagText, extraText);

        if (fields < 2) {
            printf("Error (line %d): expected 'step inlet'\n", lineNumber);
            errors++;
            continue;
        }
        if (fields > 3) {
            printf("Error (line %d): extra data after the inlet\n", lineNumber);
            errors++;
            continue;
        }

        int priority = VEHICLE_NORMAL;
        if (fields == 3) {
            if (toupper(flagText[0]) == 'P' && flagText[1] == '\0') {
                priority = VEHICLE_PRIORITY;
            } else {
                printf("Error (line %d): unknown flag '%s' (use P for a priority vehicle)\n",
                       lineNumber, flagText);
                errors++;
                continue;
            }
        }

        if (step < 0 || step > MAX_SCENARIO_STEP) {
            printf("Error (line %d): step must be from 0 to %d\n", lineNumber, MAX_SCENARIO_STEP);
            errors++;
            continue;
        }

        int inlet = -1;
        if (inletText[1] == '\0')
            inlet = inletFromLetter(inletText[0]);
        if (inlet < 0) {
            printf("Error (line %d): unknown inlet '%s'\n", lineNumber, inletText);
            errors++;
            continue;
        }

        if (eventCount >= MAX_EVENTS) {
            printf("Error: more than %d vehicles in the scenario\n", MAX_EVENTS);
            errors++;
            break;
        }

        events[eventCount].step = step;
        events[eventCount].inlet = inlet;
        events[eventCount].priority = priority;
        eventCount++;
    }

    fclose(file);

    if (errors > 0) {
        printf("Scenario rejected: %d error(s).\n", errors);
        eventCount = 0;
        return 0;
    }
    if (eventCount == 0) {
        printf("Error: the scenario has no vehicles\n");
        return 0;
    }
    return 1;
}

// ---------- Menu actions ----------

static void printConfig(const SimConfig& config) {
    printf("Lanes N/E/S/W: %d/%d/%d/%d | Green: %d steps | Yellow: %d steps\n",
           config.lanes[INLET_N], config.lanes[INLET_E],
           config.lanes[INLET_S], config.lanes[INLET_W],
           config.greenDuration, config.yellowDuration);
}

// Changes lanes on each road and the light times.
// The changes are made on a copy, so stopping in the middle changes nothing.
static void configureIntersection(SimConfig& config) {
    SimConfig newConfig = config;
    char prompt[LINE_SIZE];

    printf("Current settings: ");
    printConfig(config);

    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        sprintf(prompt, "Lanes at inlet %c (1..%d): ", INLET_LETTERS[inlet], MAX_LANES);
        int lanes = readNumber(prompt, 1, MAX_LANES);
        if (lanes < 0) return;
        newConfig.lanes[inlet] = lanes;
    }

    sprintf(prompt, "Green time in steps (1..%d): ", MAX_SIGNAL_DURATION);
    int green = readNumber(prompt, 1, MAX_SIGNAL_DURATION);
    if (green < 0) return;
    newConfig.greenDuration = green;

    sprintf(prompt, "Yellow time in steps (1..%d): ", MAX_SIGNAL_DURATION);
    int yellow = readNumber(prompt, 1, MAX_SIGNAL_DURATION);
    if (yellow < 0) return;
    newConfig.yellowDuration = yellow;

    config = newConfig;
    printf("Settings saved: ");
    printConfig(config);
}

static int configureRandomTraffic(ScenarioEvent events[], int& eventCount) {
    char prompt[LINE_SIZE];
    int probs[INLET_COUNT];

    int seed = readNumber("Random seed (0..100000): ", 0, 100000);
    if (seed < 0) return 0;

    int steps = readNumber("Generate traffic for how many steps? ", 1, MAX_SIMULATION_STEPS);
    if (steps < 0) return 0;

    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        sprintf(prompt, "Chance of a vehicle at inlet %c in each step (0..100%%): ",
                INLET_LETTERS[inlet]);
        probs[inlet] = readNumber(prompt, 0, 100);
        if (probs[inlet] < 0) return 0;
    }

    int priorityProb = readNumber("Chance that a vehicle is a priority vehicle (0..100%): ", 0, 100);
    if (priorityProb < 0) return 0;

    int tooMany = generateRandomScenario(seed, steps, probs, priorityProb, events, eventCount);
    if (eventCount == 0) {
        printf("No vehicles generated (use bigger chances or more steps).\n");
        return 0;
    }

    printf("Generated %d vehicles.\n", eventCount);
    if (tooMany)
        printf("Warning: the limit of %d vehicles was reached, later vehicles were not generated.\n",
               MAX_EVENTS);
    return 1;
}

// ---------- Running the simulation ----------

// Menu shown when the simulation is paused.
static int pauseMenu(Simulation& sim, const ScenarioEvent events[], int eventCount, int& mode) {
    char buffer[LINE_SIZE];

    while (1) {
        printf("[PAUSED] Enter = next step | a = auto | w = save | x = save and exit | q = exit: ");
        if (fgets(buffer, LINE_SIZE, stdin) == NULL)
            return OUT_EXIT;

        char command = '\0';
        sscanf(buffer, " %c", &command);
        command = tolower(command);

        if (command == '\0') return OUT_CONTINUE;      // Enter = one step

        if (command == 'a') {
            mode = MODE_AUTO;
            return OUT_CONTINUE;
        }

        if (command == 'w' || command == 'x') {
            char fileName[FILE_NAME_SIZE];
            if (readFileName("Save state to file: ", fileName) &&
                saveSimulationState(fileName, sim, events, eventCount)) {
                printf("State saved to '%s' (step %d / %d).\n", fileName, sim.step, sim.totalSteps);
                if (command == 'x') return OUT_EXIT_SAVED;
            } else if (command == 'x') {
                printf("Not saved. Choose again (q exits without saving).\n");
            }
            continue;
        }

        if (command == 'q') return OUT_EXIT;

        printf("Unknown command.\n");
    }
}

// One simulation step with the animation.
static int executeStep(Simulation& sim, const ScenarioEvent events[], int eventCount, int& mode) {
    int keyPressed = 0;

    spawnVehicles(sim, events, eventCount);
    applyPriorityRule(sim);
    updateMaxQueues(sim);

    clearScreen();
    displayState(sim, -1, "WAITING", mode);
    if (mode == MODE_AUTO)
        keyPressed = waitMsOrKey(STEP_DELAY_MS);

    serveVehicles(sim);

    int anyCrossing = 0;
    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        for (int lane = 0; lane < sim.config.lanes[inlet]; lane++) {
            if (sim.crossing[inlet][lane].active)
                anyCrossing = 1;
        }
    }

    if (anyCrossing) {
        for (int frame = 0; frame < ANIM_FRAMES; frame++) {
            clearScreen();
            displayState(sim, frame, "CROSSING", mode);
            if (mode == MODE_AUTO && !keyPressed)
                keyPressed = waitMsOrKey(ANIM_FRAME_MS);
        }
    }

    finishSimulationStep(sim);

    // a key was pressed in auto mode -> pause after this step
    if (keyPressed)
        mode = MODE_STEP;

    if (mode == MODE_STEP && sim.step < sim.totalSteps)
        return pauseMenu(sim, events, eventCount, mode);

    return OUT_CONTINUE;
}

static void runSimulation(Simulation& sim, const ScenarioEvent events[], int eventCount, int mode) {
    int outcome = OUT_CONTINUE;

    while (sim.step < sim.totalSteps && outcome == OUT_CONTINUE)
        outcome = executeStep(sim, events, eventCount, mode);

    clearScreen();
    displaySummary(sim);

    if (outcome == OUT_EXIT_SAVED) return;
    if (outcome == OUT_EXIT) {
        printf("\nSimulation stopped by the user (not saved).\n");
        return;
    }

    // The simulation reached the end, offer to save the final state.
    char answer[LINE_SIZE];
    printf("\nSave final state to a file? (y/n): ");
    if (fgets(answer, LINE_SIZE, stdin) != NULL) {
        char letter = '\0';
        sscanf(answer, " %c", &letter);
        if (tolower(letter) == 'y') {
            char fileName[FILE_NAME_SIZE];
            if (readFileName("Save state to file: ", fileName) &&
                saveSimulationState(fileName, sim, events, eventCount))
                printf("State saved to '%s'.\n", fileName);
        }
    }
}

static void runNewSimulation(const SimConfig& config, const ScenarioEvent events[], int eventCount) {
    int steps = readNumber("How many steps to simulate? ", 1, MAX_SIMULATION_STEPS);
    if (steps < 0) return;

    int choice = readNumber("Start in mode (1 = Auto, 2 = Step by step): ", 1, 2);
    if (choice < 0) return;
    int mode = (choice == 1) ? MODE_AUTO : MODE_STEP;

    Simulation sim;
    simulationInit(sim, config);
    sim.totalSteps = steps;

    runSimulation(sim, events, eventCount, mode);
}

static void resumeSavedSimulation(SimConfig& config, ScenarioEvent events[],
                                  int& eventCount, int& scenarioLoaded) {
    char fileName[FILE_NAME_SIZE];
    if (!readFileName("Saved state file name: ", fileName))
        return;

    Simulation sim;
    if (!loadSimulationState(fileName, sim, events, eventCount))
        return;

    config = sim.config;     // the saved settings become the current settings
    scenarioLoaded = (eventCount > 0);
    printf("Loaded state at step %d / %d (served: %d).\n", sim.step, sim.totalSteps, sim.stats.served);
    printConfig(config);

    if (sim.step >= sim.totalSteps) {
        int extra = readNumber("The simulation is finished. Add how many steps (0 = show summary)? ",
                               0, MAX_SIMULATION_STEPS - sim.totalSteps);
        if (extra < 0) return;
        sim.totalSteps += extra;
    }

    if (sim.step >= sim.totalSteps) {
        displaySummary(sim);
        return;
    }

    int choice = readNumber("Resume in mode (1 = Auto, 2 = Step by step): ", 1, 2);
    if (choice < 0) return;
    int mode = (choice == 1) ? MODE_AUTO : MODE_STEP;

    runSimulation(sim, events, eventCount, mode);
}

int main() {
    ScenarioEvent events[MAX_EVENTS];
    SimConfig config;
    int eventCount = 0;
    int scenarioLoaded = 0;

    configInit(config);

    printf("=== Intersection simulation ===\n");
    printConfig(config);

    while (1) {
        printf("\n1. Load scenario from file\n");
        printf("2. Generate random traffic\n");
        printf("3. Run new simulation\n");
        printf("4. Load saved state and resume\n");
        printf("5. Settings (lanes, light times)\n");
        printf("0. Exit\n");

        int choice = readNumber("Choice: ", 0, 5);
        if (choice <= 0) break;

        if (choice == 1) {
            char fileName[FILE_NAME_SIZE];
            if (!readFileName("Scenario file name: ", fileName))
                continue;
            scenarioLoaded = loadScenario(fileName, events, eventCount);
            if (scenarioLoaded)
                printf("Loaded %d vehicles.\n", eventCount);
        } else if (choice == 2) {
            scenarioLoaded = configureRandomTraffic(events, eventCount);
        } else if (choice == 3) {
            if (!scenarioLoaded) {
                printf("Load or generate a scenario first (option 1 or 2).\n");
                continue;
            }
            runNewSimulation(config, events, eventCount);
        } else if (choice == 4) {
            resumeSavedSimulation(config, events, eventCount, scenarioLoaded);
        } else {
            configureIntersection(config);
        }
    }

    return 0;
}