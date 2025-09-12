/* shell/include/builtins.h */
#ifndef SHELL_BUILTINS_H
#define SHELL_BUILTINS_H

#include "shell.h"

/* Try to run a builtin command (currently: "hop").
   Returns 1 if argv[0] was a builtin and it was executed,
           0 if not a builtin (caller should handle otherwise). */
int try_run_builtin(int argc, char **argv, ShellState *S);

#endif /* SHELL_BUILTINS_H */
