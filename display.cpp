#include <stdio.h>
#include <stdlib.h>
#include "display.h"
#include "simulation.h"

void clearScreen() {
#ifdef _WIN32
    system("cls");
#else
    printf("\033[H\033[J");
#endif
}

// ---------- Helpers for the ASCII picture ----------

// Writes text into the picture. Parts outside the picture are ignored.
static void putText(char grid[GRID_ROWS][GRID_COLS], int row, int col, const char* text) {
    if (row < 0 || row >= GRID_ROWS) return;
    for (int i = 0; text[i] != '\0'; i++) {
        int c = col + i;
        if (c >= 0 && c < GRID_COLS - 1)
            grid[row][c] = text[i];
    }
}

// Writes the vehicle number as "012", or "012!" for a priority vehicle.
static void vehicleText(char text[], int id, int priority) {
    if (priority == VEHICLE_PRIORITY)
        sprintf(text, "%03d!", id);
    else
        sprintf(text, "%03d", id);
}

// Draws the same pattern on the left and on the right road.
static void drawHorizontalRoad(char grid[GRID_ROWS][GRID_COLS], int fromCol, int toCol) {
    for (int c = fromCol; c <= toCol; c++) {
        grid[8][c] = '_';
        grid[20][c] = '_';
        grid[10][c] = '-';
        grid[12][c] = '-';
        grid[14][c] = '=';
        grid[16][c] = '-';
        grid[18][c] = '-';
    }
}

// Draws the same pattern on the top and on the bottom road.
static void drawVerticalRoad(char grid[GRID_ROWS][GRID_COLS], int fromRow, int toRow) {
    for (int r = fromRow; r <= toRow; r++) {
        grid[r][26] = '|';
        grid[r][54] = '|';
        grid[r][31] = ':';
        grid[r][35] = ':';
        grid[r][40] = '|';
        grid[r][45] = ':';
        grid[r][49] = ':';
    }
}

static void drawRoads(char grid[GRID_ROWS][GRID_COLS]) {
    drawVerticalRoad(grid, 1, 7);
    drawVerticalRoad(grid, 21, 25);
    drawHorizontalRoad(grid, 8, 25);
    drawHorizontalRoad(grid, 55, 74);
    grid[8][26] = '|';
    grid[8][54] = '|';
    putText(grid, 14, 38, "_   _");
}

// Position of the first slot of a lane on each road:
//   N: row 8,  column 28 + 4 * lane       (queue goes up)
//   S: row 20, column 42 + 4 * lane       (queue goes down)
//   E: row 9 + 2 * lane, column 51        (queue goes right)
//   W: row 15 + 2 * lane, column 27       (queue goes left)

static void drawLights(char grid[GRID_ROWS][GRID_COLS], const Simulation& sim) {
    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        char tag[4] = {'[', lightLetter(sim.lights, inlet), ']', '\0'};

        for (int lane = 0; lane < sim.config.lanes[inlet]; lane++) {
            if (inlet == INLET_N) putText(grid, 8, 28 + lane * 4, tag);
            if (inlet == INLET_S) putText(grid, 20, 42 + lane * 4, tag);
            if (inlet == INLET_E) putText(grid, 9 + lane * 2, 51, tag);
            if (inlet == INLET_W) putText(grid, 15 + lane * 2, 27, tag);
        }
    }
}

static void drawWaitingVehicles(char grid[GRID_ROWS][GRID_COLS], const Simulation& sim) {
    char text[16];

    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        for (int lane = 0; lane < sim.config.lanes[inlet]; lane++) {
            const Queue& queue = sim.queues[inlet][lane];

            for (int slot = 0; slot < QUEUE_SLOTS && slot < queue.count; slot++) {
                vehicleText(text, queue.items[slot].id, queue.items[slot].priority);

                if (inlet == INLET_N) putText(grid, 7 - slot, 28 + lane * 4, text);
                if (inlet == INLET_S) putText(grid, 21 + slot, 42 + lane * 4, text);
                if (inlet == INLET_E) putText(grid, 9 + lane * 2, 56 + slot * 5, text);
                if (inlet == INLET_W) putText(grid, 15 + lane * 2, 21 - slot * 5, text);
            }
        }
    }
}

static void drawCrossingVehicles(char grid[GRID_ROWS][GRID_COLS],
                                 const Simulation& sim, int animFrame) {
    if (animFrame < 0 || animFrame >= ANIM_FRAMES) return;

    char text[16];

    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        for (int lane = 0; lane < sim.config.lanes[inlet]; lane++) {
            if (!sim.crossing[inlet][lane].active) continue;

            vehicleText(text, sim.crossing[inlet][lane].id, sim.crossing[inlet][lane].priority);

            if (inlet == INLET_N) putText(grid, 8 + animFrame * 4, 28 + lane * 4, text);
            if (inlet == INLET_S) putText(grid, 20 - animFrame * 4, 42 + lane * 4, text);
            if (inlet == INLET_E) putText(grid, 9 + lane * 2, 52 - animFrame * 10, text);
            if (inlet == INLET_W) putText(grid, 15 + lane * 2, 26 + animFrame * 10, text);
        }
    }
}

static void drawIntersection(const Simulation& sim, int animFrame) {
    char grid[GRID_ROWS][GRID_COLS];

    for (int r = 0; r < GRID_ROWS; r++) {
        for (int c = 0; c < GRID_COLS - 1; c++)
            grid[r][c] = ' ';
        grid[r][GRID_COLS - 1] = '\0';
    }

    drawRoads(grid);
    drawLights(grid, sim);
    drawWaitingVehicles(grid, sim);
    drawCrossingVehicles(grid, sim, animFrame);

    for (int r = 0; r < GRID_ROWS; r++)
        printf("%s\n", grid[r]);
}

// ---------- Screens ----------

// Prints the vehicles of one lane (at most 10, the rest is only counted).
static void printLaneQueue(const Queue& queue) {
    if (queue.count == 0) {
        printf("empty");
        return;
    }

    int shown = queue.count;
    if (shown > 10) shown = 10;

    for (int i = 0; i < shown; i++) {
        if (queue.items[i].priority == VEHICLE_PRIORITY)
            printf("[%03d!] ", queue.items[i].id);
        else
            printf("[%03d] ", queue.items[i].id);
    }

    if (queue.count > shown)
        printf("... +%d more", queue.count - shown);
}

void displayState(const Simulation& sim, int animFrame, const char* phaseNote, int mode) {
    printf("TRAFFIC INTERSECTION [%s | %s]    STEP %d / %d\n",
           phaseNote, mode == MODE_AUTO ? "AUTO" : "STEP",
           sim.step + 1, sim.totalSteps);
    printf("Phase: %s | Signal: %s | Next change in: %d step(s)\n",
           sim.lights.phase == PHASE_NS ? "N-S" : "E-W",
           sim.lights.color == GREEN ? "GREEN" : "YELLOW",
           sim.lights.remaining);
    printf("Lanes N/E/S/W: %d/%d/%d/%d\n\n",
           sim.config.lanes[INLET_N], sim.config.lanes[INLET_E],
           sim.config.lanes[INLET_S], sim.config.lanes[INLET_W]);

    drawIntersection(sim, animFrame);

    printf("\nCAR QUEUES (first vehicle on the left)\n");
    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        printf("Inlet %c [%s | waiting: %d | priority: %d]\n",
               INLET_LETTERS[inlet], lightName(sim.lights, inlet),
               inletQueueLength(sim, inlet), inletPriorityCount(sim, inlet));

        for (int lane = 0; lane < sim.config.lanes[inlet]; lane++) {
            printf("  Lane %d: ", lane + 1);
            printLaneQueue(sim.queues[inlet][lane]);
            printf("\n");
        }
    }

    printf("\nArrived: %d | Passed: %d | Rejected: %d   (! = priority vehicle)\n",
           sim.stats.arrived, sim.stats.served, sim.stats.rejected);
    if (mode == MODE_AUTO)
        printf("[AUTO] Press any key to pause.\n");
}

void displaySummary(const Simulation& sim) {
    double averageWait = 0;
    if (sim.stats.served > 0)
        averageWait = (double)sim.stats.totalWaitSteps / sim.stats.served;

    printf("\n===== SIMULATION SUMMARY (%d steps) =====\n", sim.step);
    printf("Vehicles that appeared:   %d\n", sim.stats.arrived);
    printf("Vehicles served:          %d\n", sim.stats.served);
    printf("Vehicles rejected:        %d\n", sim.stats.rejected);
    printf("Priority vehicles served: %d\n", sim.stats.priorityServed);
    printf("Average wait time:        %.2f steps\n", averageWait);

    printf("\nInlet | lanes | final queue | maximum queue | served\n");
    for (int inlet = 0; inlet < INLET_COUNT; inlet++) {
        printf("  %c   | %5d | %11d | %13d | %6d\n",
               INLET_LETTERS[inlet], sim.config.lanes[inlet],
               inletQueueLength(sim, inlet), sim.stats.maxQueue[inlet],
               sim.stats.servedByInlet[inlet]);
    }
}