#include <termios.h>
#include <unistd.h>
#include <sys/select.h>

int waitMsOrKey(int milliseconds) {
    struct termios oldMode;
    tcgetattr(STDIN_FILENO, &oldMode);

    struct termios rawMode = oldMode;
    rawMode.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &rawMode);

    // Set up file descriptor set for stdin
    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(STDIN_FILENO, &readfds);

    // Set timeout
    struct timeval tv;
    tv.tv_sec = milliseconds / 1000;
    tv.tv_usec = (milliseconds % 1000) * 1000;

    // Sleep until input arrives OR timeout expires
    int ready = select(STDIN_FILENO + 1, &readfds, nullptr, nullptr, &tv);

    int pressed = 0;
    if (ready > 0) {
        char ch;
        if (read(STDIN_FILENO, &ch, 1) > 0) {
            pressed = 1;
        }
    }

    tcsetattr(STDIN_FILENO, TCSANOW, &oldMode);
    return pressed;
}
