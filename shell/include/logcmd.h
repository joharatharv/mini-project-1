/* shell/include/logcmd.h */
#ifndef SHELL_LOGCMD_H
#define SHELL_LOGCMD_H

#include "shell.h"

/* B.3: log
   Syntax: log (purge | execute <index>)?
   Behavior:
   - No args: print history oldest→newest.
   - purge: clear in-memory history and save to disk.
   - execute <index>: run the command at the given index
     where index is 1 = newest, 2 = next newest, ...
     Do NOT store the executed command back into history.
   Returns 0 on success, non-zero on error (e.g., bad index).
*/
int cmd_log(int argc, char **argv, ShellState *S);

#endif /* SHELL_LOGCMD_H */
