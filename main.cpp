// BUILD: g++ -Wall -Wextra -o intersection main.cpp simulation.cpp saveload.cpp display.cpp terminal.cpp

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "types.h"
#include "simulation.h"
#include "saveload.h"
#include "display.h"
#include "terminal.h"

#define OUT_CONTINUE 0
#define OUT_EXIT 1
#define OUT_EXIT_SAVED 2

static int readNumber(const char prompt[], int minimum, int maximum) {
    char buffer[LINE_SIZE];

    while (1) {
        printf("%s", prompt);
        if (!fgets(buffer, LINE_SIZE, stdin))
            return -1;

        int value;
        char extra;
        if (sscanf(buffer, "%d %c", &value, &extra) != 1) {
            printf("Invalid input.\n");
            continue;
        }

        if (value < minimum || value > maximum) {
            printf("Choose a value between %d and %d.\n", minimum, maximum);
            continue;
        }

        return value;
    }
}

static int readFileName(const char prompt[], char fileName[]) {
    printf("%s", prompt);
    if (!fgets(fileName, FILE_NAME_SIZE, stdin))
        return 0;

    int len = (int)strlen(fileName);
    while (len > 0 && (fileName[len - 1] == '\n' || fileName[len - 1] == '\r')) {
        fileName[len - 1] = '\0';
        len--;
    }
    return len > 0;
}

static int inletFromText(const char text[]) {
    if (text[1] != '\0')
        return -1;

    char letter = (char)toupper((unsigned char)text[0]);
    for (int i = 0; i < INLET_COUNT; i++) {
        if (INLET_LETTERS[i] == letter)
            return i;
    }
    return -1;
}

static int priorityFromText(const char text[]) {
    if ((text[0] == 'P' || text[0] == 'p') && text[1] == '\0')
        return VEHICLE_PRIORITY;
    return -1;
}

static int loadScenario(const char fileName[], ScenarioEvent events[], int& eventCount) {
    char line[LINE_SIZE];
    int lineNumber = 0;
    int errors = 0;

    eventCount = 0;

    FILE* f = fopen(fileName, "r");
    if (!f) {
        printf("Error: cannot open '%s'.\n", fileName);
        return 0;
    }

    while (fgets(line, LINE_SIZE, f)) {
        int step = 0;
        char inletText[LINE_SIZE];
        char flagText[LINE_SIZE];
        char extraText[LINE_SIZE];
        lineNumber++;

        if (line[0] == '#')
            continue;

        int fields = sscanf(line, "%d %s %s %s", &step, inletText, flagText, extraText);
        if (fields == EOF)
            continue;

        if (fields < 2) {
            printf("Line %d: expected '<step> <inlet> [P]'.\n", lineNumber);
            errors++;
            continue;
        }
        if (fields > 3) {
            printf("Line %d: unexpected extra text.\n", lineNumber);
            errors++;
            continue;
        }
        if (step < 0 || step > MAX_SCENARIO_STEP) {
            printf("Line %d: step must be in range 0..%d.\n", lineNumber, MAX_SCENARIO_STEP);
            errors++;
            continue;
        }

        int inlet = inletFromText(inletText);
        if (inlet < 0) {
            printf("Line %d: invalid inlet '%s' (use N, E, S or W).\n", lineNumber, inletText);
            errors++;
            continue;
        }

        int priority = VEHICLE_NORMAL;
        if (fields == 3)
            priority = priorityFromText(flagText);
        if (priority < 0) {
            printf("Line %d: unknown flag '%s' (only P is allowed).\n", lineNumber, flagText);
            errors++;
            continue;
        }

        if (eventCount >= MAX_EVENTS) {
            printf("Error: too many vehicles (maximum is %d).\n", MAX_EVENTS);
            errors++;
            break;
        }

        events[eventCount].step = step;
        events[eventCount].inlet = inlet;
        events[eventCount].priority = priority;
        eventCount++;
    }

    fclose(f);

    if (errors > 0) {
        printf("Scenario rejected (%d error(s)).\n", errors);
        eventCount = 0;
        return 0;
    }
    if (eventCount == 0) {
        printf("Error: the scenario has no vehicles.\n");
        return 0;
    }
    return 1;
}

static void menuLoadScenario(ScenarioEvent events[], int& eventCount, int& scenarioLoaded) {
    char fileName[FILE_NAME_SIZE];

    if (!readFileName("Scenario file: ", fileName))
        return;

    scenarioLoaded = loadScenario(fileName, events, eventCount);
    if (scenarioLoaded)
        printf("Loaded %d vehicles.\n", eventCount);
}

static void printConfig(const SimConfig& config) {
    printf("Lanes N/E/S/W: %d/%d/%d/%d | Green: %d steps | Yellow: %d steps\n",
           config.lanes[INLET_N], config.lanes[INLET_E],
           config.lanes[INLET_S], config.lanes[INLET_W],
           config.greenDuration, config.yellowDuration);
}

static void configureIntersection(SimConfig& config) {
    char prompt[LINE_SIZE];

    printf("Current: ");
    printConfig(config);

    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        sprintf(prompt, "Lanes at inlet %c (1..%d): ", INLET_LETTERS[inlet], MAX_LANES);
        int lanes = readNumber(prompt, 1, MAX_LANES);
        if (lanes < 0)
            return;
        config.lanes[inlet] = lanes;
    }

    sprintf(prompt, "Green duration in steps (1..%d): ", MAX_SIGNAL_DURATION);
    int green = readNumber(prompt, 1, MAX_SIGNAL_DURATION);
    if (green < 0)
        return;
    config.greenDuration = green;

    sprintf(prompt, "Yellow duration in steps (1..%d): ", MAX_SIGNAL_DURATION);
    int yellow = readNumber(prompt, 1, MAX_SIGNAL_DURATION);
    if (yellow < 0)
        return;
    config.yellowDuration = yellow;

    printf("Updated: ");
    printConfig(config);
}

static int configureRandomTraffic(ScenarioEvent events[], int& eventCount) {
    char prompt[LINE_SIZE];
    int probs[INLET_COUNT];

    int seed = readNumber("Seed (0..100000): ", 0, 100000);
    if (seed < 0)
        return 0;

    int steps = readNumber("Number of steps to generate: ", 1, MAX_SIMULATION_STEPS);
    if (steps < 0)
        return 0;

    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        sprintf(prompt, "Spawn chance at inlet %c per step (0..100%%): ", INLET_LETTERS[inlet]);
        probs[inlet] = readNumber(prompt, 0, 100);
        if (probs[inlet] < 0)
            return 0;
    }

    int priorityProb = readNumber("Priority vehicle chance (0..100%): ", 0, 100);
    if (priorityProb < 0)
        return 0;

    int capped = generateRandomScenario(seed, steps, probs, priorityProb, events, eventCount);
    if (eventCount == 0) {
        printf("No vehicles generated.\n");
        return 0;
    }

    printf("Generated %d vehicles.\n", eventCount);
    if (capped)
        printf("Notice: capped at %d events.\n", MAX_EVENTS);
    return 1;
}

static int pauseMenu(Simulation& sim, const ScenarioEvent events[], int eventCount, int& mode) {
    char buffer[LINE_SIZE];

    while (true) {
        printf("[PAUSED] Enter = step | a = auto | w = save | x = save & quit | q = quit: ");

        if (!fgets(buffer, LINE_SIZE, stdin)) {
            return OUT_EXIT;
        }

        char cmd = '\0';
        sscanf(buffer, " %c", &cmd);
        cmd = (char)tolower((unsigned char)cmd);

        switch (cmd) {
            case '\0':
                return OUT_CONTINUE;

            case 'a':
                mode = MODE_AUTO;
                return OUT_CONTINUE;

            case 'w': {
                char fileName[FILE_NAME_SIZE];
                if (readFileName("Target file: ", fileName) &&
                    saveSimulationState(fileName, sim, events, eventCount)) {
                    printf("Saved to '%s' (step %d/%d).\n", fileName, sim.step, sim.totalSteps);
                }
                break;
            }

            case 'x': {
                char fileName[FILE_NAME_SIZE];
                if (readFileName("Target file: ", fileName) &&
                    saveSimulationState(fileName, sim, events, eventCount)) {
                    printf("Saved to '%s' (step %d/%d).\n", fileName, sim.step, sim.totalSteps);
                    return OUT_EXIT_SAVED;
                }
                printf("Save failed; choose another action.\n");
                break;
            }

            case 'q':
                return OUT_EXIT;

            default:
                printf("Invalid option.\n");
                break;
        }
    }
}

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

    if (outcome == OUT_EXIT_SAVED)
        return;
    if (outcome == OUT_EXIT) {
        printf("\nExited early without saving.\n");
        return;
    }

    char answer[LINE_SIZE];
    printf("\nSave final state to file? (y/n): ");
    if (fgets(answer, LINE_SIZE, stdin)) {
        char ch = '\0';
        sscanf(answer, " %c", &ch);
        if (tolower((unsigned char)ch) == 'y') {
            char fileName[FILE_NAME_SIZE];
            if (readFileName("Target file: ", fileName) &&
                saveSimulationState(fileName, sim, events, eventCount)) {
                printf("Saved to '%s'.\n", fileName);
            }
        }
    }
}

static void runNewSimulation(const SimConfig& config, const ScenarioEvent events[], int eventCount) {
    int steps = readNumber("Steps to simulate: ", 1, MAX_SIMULATION_STEPS);
    if (steps < 0)
        return;

    int choice = readNumber("Mode (1 = Auto, 2 = Step): ", 1, 2);
    if (choice < 0)
        return;

    Simulation sim;
    simulationInit(sim, config);
    sim.totalSteps = steps;

    runSimulation(sim, events, eventCount, choice == 1 ? MODE_AUTO : MODE_STEP);
}

static void resumeSavedSimulation(SimConfig& config, ScenarioEvent events[],
                                  int& eventCount, int& scenarioLoaded) {
    char fileName[FILE_NAME_SIZE];
    if (!readFileName("Saved state file: ", fileName))
        return;

    Simulation sim;
    if (!loadSimulationState(fileName, sim, events, eventCount))
        return;

    config = sim.config;
    scenarioLoaded = (eventCount > 0);
    printf("Loaded state at step %d/%d (served: %d).\n", sim.step, sim.totalSteps, sim.stats.served);
    printConfig(config);

    if (sim.step >= sim.totalSteps) {
        int extra = readNumber("Simulation already finished. Add steps (0 = summary only): ",
                               0, MAX_SIMULATION_STEPS - sim.totalSteps);
        if (extra < 0)
            return;
        sim.totalSteps += extra;
    }

    if (sim.step >= sim.totalSteps) {
        displaySummary(sim);
        return;
    }

    int choice = readNumber("Resume mode (1 = Auto, 2 = Step): ", 1, 2);
    if (choice < 0)
        return;

    runSimulation(sim, events, eventCount, choice == 1 ? MODE_AUTO : MODE_STEP);
}

int main() {
    ScenarioEvent events[MAX_EVENTS];
    SimConfig config;
    int eventCount = 0;
    int scenarioLoaded = 0;

    configInit(config);

    printf("Intersection simulation\n");
    printConfig(config);

    while (1) {
        printf("\n1. Load scenario from file\n");
        printf("2. Generate random traffic\n");
        printf("3. Run new simulation\n");
        printf("4. Load saved state and resume\n");
        printf("5. Configure lanes and lights\n");
        printf("0. Exit\n");

        int choice = readNumber("Option: ", 0, 5);
        if (choice <= 0)
            break;

        switch (choice) {
            case 1:
                menuLoadScenario(events, eventCount, scenarioLoaded);
                break;
            case 2:
                scenarioLoaded = configureRandomTraffic(events, eventCount);
                break;
            case 3:
                if (!scenarioLoaded)
                    printf("Load or generate a scenario first (option 1 or 2), or load a saved state (option 4).\n");
                else
                    runNewSimulation(config, events, eventCount);
                break;
            case 4:
                resumeSavedSimulation(config, events, eventCount, scenarioLoaded);
                break;
            case 5:
                configureIntersection(config);
                break;
        }
    }

    return 0;
}