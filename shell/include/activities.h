/* shell/include/activities.h */
#ifndef SHELL_ACTIVITIES_H
#define SHELL_ACTIVITIES_H

#include "shell.h"

/* E.1: activities
   Syntax: activities
   Prints each process spawned by the shell that is still running or stopped:
     [pid] : command_name - State
   Output must be sorted lexicographically by command_name (ASCII order).
*/
int cmd_activities(int argc, char **argv, ShellState *S);

#endif /* SHELL_ACTIVITIES_H */
