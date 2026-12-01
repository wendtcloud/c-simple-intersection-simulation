// Traffic intersection simulation - basic requirements (a-d)
// Build: g++ -Wall -Wextra -o intersection main.cpp simulation.cpp display.cpp

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "types.h"
#include "simulation.h"
#include "display.h"

// ===================================================================
// SCENARIO FILE PARSING
// Format: one line = "step inlet", for example: 3 N
// Empty lines and lines beginning with # are ignored.
// ===================================================================

static int inletFromLetter(char letter) {
    letter = (char)toupper((unsigned char)letter);

    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        if (INLET_LETTERS[inlet] == letter)
            return inlet;
    }

    return -1;
}

static int loadScenario(const char fileName[],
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
// TEXT USER INTERFACE & SIMULATION LOOP
// ===================================================================

static int readNumber(const char prompt[], int minimum, int maximum) {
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

static int readFileName(char fileName[]) {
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

static void executeAnimatedStep(Simulation& sim,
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
    }

    finishSimulationStep(sim);
}

static void runSimulation(const ScenarioEvent events[], int eventCount) {
    int steps = readNumber("How many steps to simulate? ",
                           1, MAX_SIMULATION_STEPS);

    if (steps < 0) return;

    static Simulation sim;

    simulationInit(sim);
    sim.totalSteps = steps;

    for (int i = 0; i < steps; i++)
        executeAnimatedStep(sim, events, eventCount);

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