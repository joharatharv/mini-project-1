/* shell/include/ping.h */
#ifndef SHELL_PING_H
#define SHELL_PING_H

#include "shell.h"

/* E.2: ping
   Syntax: ping <pid> <signal_number>
   - Sends signal_number % 32 to the given pid.
   - On success:  "Sent signal <signal_number> to process with pid <pid>"
   - If no such process: "No such process found"
   Returns 0 on success, non-zero on failure.
*/
int cmd_ping(int argc, char **argv, ShellState *S);

#endif /* SHELL_PING_H */
