#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "display.h"
#include "simulation.h"

// ===================================================================
// TERMINAL & GRID HELPERS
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

static void putText(char grid[GRID_ROWS][GRID_COLS], int row, int col, const char* text) {
    if (row < 0 || row >= GRID_ROWS) return;
    for (int i = 0; text[i] != '\0'; i++) {
        int c = col + i;
        if (c >= 0 && c < GRID_COLS - 1)
            grid[row][c] = text[i];
    }
}

static void displayLaneQueue(const Queue& queue) {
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

// ===================================================================
// INTERSECTION LAYERS (SRP: road -> signals -> queues -> crossing cars)
// ===================================================================

static void drawRoadLayout(char grid[GRID_ROWS][GRID_COLS]) {
    // Vertical road boundaries (cols 26 and 54); junction box is rows 8..20
    for (int r = 1; r <= 7; r++) {
        grid[r][26] = '|';
        grid[r][54] = '|';
    }
    for (int r = 21; r <= 25; r++) {
        grid[r][26] = '|';
        grid[r][54] = '|';
    }

    // Lane dividers on vertical approaches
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

    // Horizontal lane separators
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
}

static void drawPerLaneLights(char grid[GRID_ROWS][GRID_COLS], const TrafficLights& lights) {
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
                r = 15 + (lane % 3) * 2;
                c = 27;
            }

            putText(grid, r, c, tag);
        }
    }
}

static void drawQueuedVehicles(char grid[GRID_ROWS][GRID_COLS], const Simulation& sim) {
    char buf[16];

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

    // South approach queues (rows 21..23 going down)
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

    // East approach queues (top half of horizontal road, rows 9, 11, 13)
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

    // West approach queues (bottom half of horizontal road, rows 15, 17, 19)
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
}

static void crossingPos(int inlet, int lane, int frame, int& row, int& col) {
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
        row = 15 + (safeLane % 3) * 2;
        col = 26 + frame * 10;
    }
}

static void drawCrossingVehicles(char grid[GRID_ROWS][GRID_COLS],
                                 const Simulation& sim, int animFrame) {
    if (animFrame < 0 || animFrame >= ANIM_FRAMES) return;

    char buf[16];
    for (int i = 0; i < INLET_COUNT; i++) {
        if (sim.crossing[i].active) {
            int r = 0;
            int c = 0;
            crossingPos(i, sim.crossing[i].lane, animFrame, r, c);
            snprintf(buf, sizeof(buf), "%03d", sim.crossing[i].id);
            putText(grid, r, c, buf);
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

    drawRoadLayout(grid);
    drawPerLaneLights(grid, sim.lights);
    drawQueuedVehicles(grid, sim);
    drawCrossingVehicles(grid, sim, animFrame);

    for (int r = 0; r < GRID_ROWS; r++)
        printf("%s\n", grid[r]);
}

// ===================================================================
// PUBLIC DISPLAY VIEWS
// ===================================================================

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