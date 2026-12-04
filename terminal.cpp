#include "terminal.h"
#include <termios.h>
#include <unistd.h>
#include <sys/select.h>

int waitMsOrKey(int milliseconds) {
    struct termios oldMode;
    int isTerminal = isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &oldMode) == 0;

    if (isTerminal) {
        struct termios rawMode = oldMode;
        rawMode.c_lflag &= ~(tcflag_t)(ICANON | ECHO);  // no Enter needed, no echo
        rawMode.c_cc[VMIN] = 0;                          // read() does not block
        rawMode.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &rawMode);
    }

    struct timeval timeout;
    timeout.tv_sec = milliseconds / 1000;
    timeout.tv_usec = (milliseconds % 1000) * 1000;

    fd_set readSet;
    FD_ZERO(&readSet);
    if (isTerminal) FD_SET(STDIN_FILENO, &readSet);

    // Returns when a key is available or the timeout expires.
    int ready = select(isTerminal ? STDIN_FILENO + 1 : 0,
                       isTerminal ? &readSet : NULL, NULL, NULL, &timeout);

    int pressed = 0;
    if (isTerminal && ready > 0) {
        char discard[32];
        while (read(STDIN_FILENO, discard, sizeof(discard)) > 0) {
        }
        pressed = 1;
    }

    if (isTerminal)
        tcsetattr(STDIN_FILENO, TCSANOW, &oldMode);

    return pressed;
}

#endif
// g++ -Wall -Wextra -o intersection main.cpp simulation.cpp display.cpp terminal.cpp