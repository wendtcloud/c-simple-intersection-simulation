#ifndef TERMINAL_H
#define TERMINAL_H

// Waits up to 'milliseconds'. Returns 1 as soon as the user presses a key
// (the key is consumed and ignored), 0 if the time elapsed with no key.
// If stdin is not a terminal (e.g. piped input) it simply waits.
int waitMsOrKey(int milliseconds);

#endif