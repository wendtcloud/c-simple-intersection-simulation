# Intersection simulation

Console program that simulates a four-way intersection with traffic lights.
Written in C++ without the C++ standard library (only C headers), as a project for Podstawy Programowania.

Vehicles appear on the N, E, S and W roads, wait in lane queues and cross when their road has a green light. The state of the intersection is drawn in the terminal, and a summary is printed at the end.

## Build

```
g++ -Wall -Wextra -o intersection main.cpp simulation.cpp saveload.cpp display.cpp terminal.cpp
```

Run it with:

```
./intersection
```

The key detection in `terminal.cpp` uses `termios`, so it works on Linux and macOS (not in a plain Windows build).

## Menu

```
1. Load scenario from file
2. Generate random traffic
3. Run new simulation
4. Load saved state and resume
5. Configure lanes and lights
0. Exit
```

Typical use: load a scenario (1) or generate traffic (2), optionally change settings (5), then run (3).

In auto mode, press any key to pause. When paused you can:

- Enter: next step
- `a`: back to auto
- `w`: save state to a file
- `x`: save and quit
- `q`: quit without saving

## Settings

- Lanes per road: 1 to 3
- Green time: 1 to 100 steps (default 15)
- Yellow time: 1 to 100 steps (default 3)

All limits and defaults are constants in `types.h`.

## How a step works

1. Vehicles from the scenario that appear in this step are added to the shortest lane of their road.
2. Priority rule: if the green road has no priority vehicle waiting but the other one has, the green light changes to yellow at once.
3. The state is drawn.
4. On green, the first vehicle of every lane on that road crosses. On yellow, only a priority vehicle that is first in its lane crosses.
5. Crossing is animated.
6. The lights are updated (green stays while a priority vehicle waits on it) and the step counter goes up.

A priority vehicle is placed before normal vehicles in its lane, but after other priority vehicles. It is shown with `!` after the number.

A lane holds at most 100 vehicles. If it is full, the new vehicle is counted as rejected.

## Scenario file

Plain text, one vehicle per line:

```
step inlet
step inlet P
```

`inlet` is N, E, S or W, `P` marks a priority vehicle. Lines starting with `#` are comments, empty lines are ignored.

```
# example
0 N
0 E
3 S P
7 W
```

Errors are reported with the line number, and a scenario with any error is rejected.

## Save file

Plain text file with the config, current step, lights, statistics, all lane queues and the scenario events. A saved state can be loaded from the menu and resumed in auto or step mode. The file is checked while loading and rejected with an error message if something is wrong.

## Summary

At the end the program shows: vehicles that appeared, served and rejected, priority vehicles served, average wait time (in steps), and for each road the number of lanes, final queue, maximum queue and number of served vehicles.

## Files

| File | Content |
| --- | --- |
| `types.h` | constants and data structures |
| `simulation.cpp/.h` | queues, lights, spawning, serving vehicles, random traffic |
| `saveload.cpp/.h` | saving and loading the simulation state |
| `display.cpp/.h` | drawing the intersection and the summary |
| `terminal.cpp/.h` | waiting for a key press in the terminal |
| `main.cpp` | menu, scenario loading, running the simulation |

Example files: `scenario`, `scenario_invalid`, `save_example`, `save_example_2`.
